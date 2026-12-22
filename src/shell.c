/*
 * shell.c - Student 1: read loop, command-line parsing and process execution.
 *
 * One line goes through three stages:
 *   1. shell_loop()      reads the line with getline()
 *   2. parse_line()      splits it into argv words and an ordered list of redirections
 *   3. execute_command() runs a built-in, or fork() + (child: redirections + execvp) + waitpid()
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "shell.h"
#include "redirection.h"
#include "dir_manager.h"
#include "file_ops.h"
#include "bench.h"

/* ======================================================================
 * Built-in table (team contract v1)
 * Module built-ins only. exit and cd are handled in shell_loop() because they
 * must change the state of the shell process itself.
 * ==================================================================== */

typedef int (*builtin_fn)(int argc, char **argv);

struct builtin_entry {
    const char *name;
    builtin_fn fn;
};

static const struct builtin_entry BUILTINS[] = {
    { "myls",        builtin_myls },
    { "mydu",        builtin_mydu },
    { "mylink",      builtin_mylink },
    { "mysymlink",   builtin_mysymlink },
    { "myreadlink",  builtin_myreadlink },
    { "mychmod",     builtin_mychmod },
    { "myumask",     builtin_myumask },
    { "myunlink",    builtin_myunlink },
    { "unlink_demo", builtin_unlink_demo },
    { "mycat_bench", builtin_mycat_bench },
};

static builtin_fn find_builtin(const char *name)
{
    for (size_t i = 0; i < sizeof BUILTINS / sizeof BUILTINS[0]; i++)
        if (strcmp(BUILTINS[i].name, name) == 0)
            return BUILTINS[i].fn;
    return NULL;
}

/* ======================================================================
 * Tokenizer
 * ==================================================================== */

typedef enum { TOK_END, TOK_WORD, TOK_REDIR, TOK_ERROR } tok_kind_t;

typedef struct {
    tok_kind_t kind;
    char *word;           /* TOK_WORD: heap-allocated text, owned by the caller */
    redir_type_t rtype;   /* TOK_REDIR */
    int fd;               /* TOK_REDIR: descriptor being redirected */
    int src_fd;           /* TOK_REDIR + REDIR_DUP: source descriptor */
    char op[5];           /* TOK_REDIR: operator text for messages, e.g. "2>" or "2>&1" */
    const char *err;      /* TOK_ERROR: description */
} token_t;

static int is_blank(char c)   { return c == ' ' || c == '\t' || c == '\r'; }
static int is_special(char c) { return c == '<' || c == '>' || c == '|' || c == '&' || c == ';'; }

/* Reads the next token starting at *pp and advances *pp past it.
 * Quotes are removed from words; text inside '...' or "..." is taken literally,
 * so blanks and operator characters inside quotes do not split the word. */
static void next_token(const char **pp, token_t *t)
{
    const char *s = *pp;

    memset(t, 0, sizeof *t);
    while (is_blank(*s))
        s++;

    if (*s == '\0') {
        t->kind = TOK_END;
        *pp = s;
        return;
    }

    /* Redirection operator, optionally preceded by a one-digit descriptor:
     * [N]>  [N]>>  [N]<  [N]>&M */
    const char *op = s;
    int fd = -1;
    if (isdigit((unsigned char)s[0]) && (s[1] == '>' || s[1] == '<')) {
        fd = s[0] - '0';
        op = s + 1;
    }
    if (*op == '>' || *op == '<') {
        t->kind = TOK_REDIR;
        if (*op == '<') {
            t->rtype = REDIR_IN;
            t->fd = (fd < 0) ? 0 : fd;
            op += 1;
        } else if (op[1] == '>') {
            t->rtype = REDIR_APPEND;
            t->fd = (fd < 0) ? 1 : fd;
            op += 2;
        } else if (op[1] == '&') {
            if (!isdigit((unsigned char)op[2]) || isdigit((unsigned char)op[3])) {
                t->kind = TOK_ERROR;
                t->err = "expected a single-digit descriptor after '>&' (e.g. 2>&1)";
                *pp = s;
                return;
            }
            t->rtype = REDIR_DUP;
            t->fd = (fd < 0) ? 1 : fd;
            t->src_fd = op[2] - '0';
            op += 3;
        } else {
            t->rtype = REDIR_OUT;
            t->fd = (fd < 0) ? 1 : fd;
            op += 1;
        }
        size_t len = (size_t)(op - s);          /* at most 4, e.g. "2>&1" */
        memcpy(t->op, s, len);
        t->op[len] = '\0';
        *pp = op;
        return;
    }

    if (*s == '|' || *s == '&' || *s == ';') {
        t->kind = TOK_ERROR;
        t->err = "pipes (|), background execution (&) and ';' are not supported";
        *pp = s + 1;
        return;
    }

    /* Ordinary word. The result is never longer than the rest of the line. */
    char *buf = malloc(strlen(s) + 1);
    if (buf == NULL) {
        t->kind = TOK_ERROR;
        t->err = "out of memory";
        return;
    }
    size_t n = 0;
    while (*s != '\0' && !is_blank(*s) && !is_special(*s)) {
        if (*s == '\'' || *s == '"') {
            char quote = *s++;
            while (*s != '\0' && *s != quote)
                buf[n++] = *s++;
            if (*s != quote) {
                free(buf);
                t->kind = TOK_ERROR;
                t->err = "unterminated quote";
                *pp = s;
                return;
            }
            s++;                                 /* skip the closing quote */
        } else {
            buf[n++] = *s++;
        }
    }
    buf[n] = '\0';
    t->kind = TOK_WORD;
    t->word = buf;
    *pp = s;
}

/* ======================================================================
 * Parser
 * ==================================================================== */

/* Appends a word to argv, keeping argv NULL-terminated. Takes ownership of word. */
static int argv_push(command_t *cmd, size_t *cap, char *word)
{
    if ((size_t)cmd->argc + 2 > *cap) {
        size_t ncap = (*cap == 0) ? 8 : *cap * 2;
        char **tmp = realloc(cmd->argv, ncap * sizeof *tmp);
        if (tmp == NULL) {
            free(word);
            return -1;
        }
        cmd->argv = tmp;
        *cap = ncap;
    }
    cmd->argv[cmd->argc++] = word;
    cmd->argv[cmd->argc] = NULL;
    return 0;
}

void free_command(command_t *cmd)
{
    if (cmd->argv != NULL) {
        for (int i = 0; i < cmd->argc; i++)
            free(cmd->argv[i]);
        free(cmd->argv);
    }
    for (int i = 0; i < cmd->nredirs; i++)
        free(cmd->redirs[i].path);
    memset(cmd, 0, sizeof *cmd);
}

int parse_line(const char *line, command_t *cmd)
{
    size_t cap = 0;
    const char *p = line;

    memset(cmd, 0, sizeof *cmd);

    for (;;) {
        token_t t;
        next_token(&p, &t);

        if (t.kind == TOK_END)
            break;

        if (t.kind == TOK_ERROR) {
            fprintf(stderr, "minishell: syntax error: %s\n", t.err);
            goto fail;
        }

        if (t.kind == TOK_WORD) {
            if (argv_push(cmd, &cap, t.word) < 0) {
                perror("minishell: realloc");
                goto fail;
            }
            continue;
        }

        /* TOK_REDIR: store it in written order. */
        if (cmd->nredirs == MAX_REDIRS) {
            fprintf(stderr, "minishell: syntax error: more than %d redirections\n", MAX_REDIRS);
            goto fail;
        }
        redirection_t *r = &cmd->redirs[cmd->nredirs];
        r->type = t.rtype;
        r->fd = t.fd;
        r->src_fd = t.src_fd;
        r->path = NULL;

        if (t.rtype != REDIR_DUP) {
            /* File redirections need a file name as the next token. */
            token_t f;
            next_token(&p, &f);
            if (f.kind != TOK_WORD) {
                if (f.kind == TOK_ERROR)
                    fprintf(stderr, "minishell: syntax error: %s\n", f.err);
                else
                    fprintf(stderr, "minishell: syntax error: missing file name after '%s'\n", t.op);
                goto fail;
            }
            r->path = f.word;
        }
        cmd->nredirs++;
    }

    if (cmd->argc == 0) {
        if (cmd->nredirs == 0) {
            free_command(cmd);
            return PARSE_EMPTY;
        }
        fprintf(stderr, "minishell: syntax error: missing command before redirection\n");
        goto fail;
    }
    return PARSE_OK;

fail:
    free_command(cmd);
    return PARSE_ERROR;
}

/* ======================================================================
 * Execution
 * ==================================================================== */

/* Returns 1 if some directory in PATH contains a regular file called name.
 *
 * execvp() also fails with EACCES when a PATH directory cannot be searched, even if
 * the command exists nowhere. This check separates "found but not executable" (126)
 * from "not found" (127), so that the result is the same as in bash. */
static int exists_in_path(const char *name)
{
    const char *p = getenv("PATH");

    while (p != NULL && *p != '\0') {
        size_t dlen = strcspn(p, ":");
        size_t size = dlen + strlen(name) + 3;    /* "." for an empty entry, "/", NUL */
        char *path = malloc(size);
        struct stat st;

        if (path == NULL)
            return 0;
        snprintf(path, size, "%.*s/%s", dlen > 0 ? (int)dlen : 1, dlen > 0 ? p : ".", name);
        int found = (stat(path, &st) == 0 && S_ISREG(st.st_mode));
        free(path);
        if (found)
            return 1;

        p += dlen;
        if (*p == ':')
            p++;
    }
    return 0;
}

/* Writes the buffered output of a built-in and returns its final exit status.
 * printf() only fills a buffer, so a full disk is noticed here and not in the built-in. */
static int finish_builtin(const char *name, int rc)
{
    errno = 0;
    if (fflush(stdout) != 0 || ferror(stdout)) {
        fprintf(stderr, "minishell: %s: write error: %s\n", name,
                errno != 0 ? strerror(errno) : "output incomplete");
        clearerr(stdout);
        if (rc == 0)
            rc = 1;
    }
    fflush(stderr);
    return rc;
}

int execute_command(const command_t *cmd)
{
    const char *name = cmd->argv[0];
    builtin_fn builtin = find_builtin(name);

    /* Built-in without redirections: run inside the shell process
     * (so that, e.g., myumask changes the shell's own mask). */
    if (builtin != NULL && cmd->nredirs == 0)
        return finish_builtin(name, builtin(cmd->argc, cmd->argv));

    /* Flush stdio buffers so the child does not inherit and print them again. */
    fflush(NULL);

    pid_t pid = fork();
    if (pid < 0) {
        perror("minishell: fork");
        return 1;
    }

    if (pid == 0) {
        /* ---- child ---- */
        if (apply_redirections(cmd) < 0)
            _exit(1);

        if (builtin != NULL) {
            int rc = builtin(cmd->argc, cmd->argv);
            /* Flush only the output streams, then _exit(). exit() would also clean up
             * stdin: when stdin is a regular file, glibc moves the SHARED file offset
             * back to the child's logical read position, and the parent would read
             * (and run) the following command lines a second time. */
            _exit(finish_builtin(name, rc));
        }

        execvp(name, cmd->argv);
        /* execvp only returns on failure. */
        int err = errno;
        if (err == ENOENT ||
            (err == EACCES && strchr(name, '/') == NULL && !exists_in_path(name))) {
            fprintf(stderr, "minishell: %s: command not found\n", name);
            _exit(127);
        }
        fprintf(stderr, "minishell: %s: %s\n", name, strerror(err));
        _exit(126);
    }

    /* ---- parent ---- */
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("minishell: waitpid");
            return 1;
        }
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
}

/* cd must run in the shell process; a child's chdir would not affect the shell. */
static int run_cd(const command_t *cmd)
{
    if (cmd->nredirs > 0) {
        fprintf(stderr, "minishell: cd: redirections are not supported\n");
        return 1;
    }
    const char *dir = (cmd->argc > 1) ? cmd->argv[1] : getenv("HOME");
    if (dir == NULL) {
        fprintf(stderr, "minishell: cd: HOME not set\n");
        return 1;
    }
    if (chdir(dir) < 0) {
        fprintf(stderr, "minishell: cd: %s: %s\n", dir, strerror(errno));
        return 1;
    }
    return 0;
}

/* ======================================================================
 * Read loop
 * ==================================================================== */

int shell_loop(void)
{
    /* No prompt when stdin is not a terminal: tests feed commands through a pipe. */
    int interactive = isatty(STDIN_FILENO);
    char *line = NULL;
    size_t cap = 0;
    int status = 0;

    for (;;) {
        if (interactive) {
            fputs("minishell> ", stdout);
            fflush(stdout);
        }

        ssize_t n = getline(&line, &cap, stdin);
        if (n < 0) {                              /* EOF (Ctrl-D) or read error */
            if (ferror(stdin))
                perror("minishell: getline");
            if (interactive)
                putchar('\n');
            break;
        }
        if (n > 0 && line[n - 1] == '\n')
            line[n - 1] = '\0';

        command_t cmd;
        int rc = parse_line(line, &cmd);
        if (rc == PARSE_EMPTY)
            continue;                             /* empty line: just prompt again */
        if (rc == PARSE_ERROR) {
            status = 2;
            continue;                             /* message printed, keep running */
        }

        if (strcmp(cmd.argv[0], "exit") == 0) {
            if (cmd.argc > 1) {
                char *end;
                long v = strtol(cmd.argv[1], &end, 10);
                if (end == cmd.argv[1] || *end != '\0') {
                    fprintf(stderr, "minishell: exit: numeric argument required\n");
                    status = 2;
                } else {
                    status = (int)(v & 0xff);
                }
            }
            free_command(&cmd);
            break;
        }

        if (strcmp(cmd.argv[0], "cd") == 0)
            status = run_cd(&cmd);
        else
            status = execute_command(&cmd);

        free_command(&cmd);
    }

    free(line);
    return status;
}
