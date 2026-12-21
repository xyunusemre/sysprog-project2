/*
 * shell.h - Student 1: command representation, parser and executor of the mini-shell.
 */
#ifndef SHELL_H
#define SHELL_H

#define MAX_REDIRS 16

/* Kinds of redirection supported by the parser. */
typedef enum {
    REDIR_OUT,     /* [N]>  file : O_WRONLY | O_CREAT | O_TRUNC  (N defaults to 1) */
    REDIR_APPEND,  /* [N]>> file : O_WRONLY | O_CREAT | O_APPEND (N defaults to 1) */
    REDIR_IN,      /* [N]<  file : O_RDONLY                      (N defaults to 0) */
    REDIR_DUP      /* [N]>&M     : dup2(M, N), e.g. 2>&1         (N defaults to 1) */
} redir_type_t;

typedef struct {
    redir_type_t type;
    int fd;        /* descriptor that is redirected (0-9) */
    int src_fd;    /* REDIR_DUP only: descriptor copied from (1 in 2>&1) */
    char *path;    /* file name; NULL for REDIR_DUP */
} redirection_t;

/* One parsed command line. Redirections are stored in the order they were
 * written, because they must be applied left to right (RQ1 / H4). */
typedef struct {
    char **argv;                       /* NULL-terminated argument vector */
    int argc;
    redirection_t redirs[MAX_REDIRS];
    int nredirs;
} command_t;

/* Return values of parse_line(). */
#define PARSE_OK     0
#define PARSE_EMPTY  1   /* blank line: nothing to run, not an error */
#define PARSE_ERROR -1   /* syntax error: message already printed to stderr */

int  parse_line(const char *line, command_t *cmd);
void free_command(command_t *cmd);

/* Runs a parsed command and returns its exit status (0-255). */
int  execute_command(const command_t *cmd);

/* Interactive read-parse-execute loop. Returns the shell's exit status. */
int  shell_loop(void);

#endif /* SHELL_H */
