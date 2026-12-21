/*
 * redirection.c - Student 1: applies the redirections of a command in the child process.
 *
 * Redirections are applied strictly from left to right. Each one changes what a
 * descriptor number refers to at that moment, so the order matters:
 *   cmd > f 2>&1   : fd1 -> f, then fd2 -> (what fd1 is now) = f        => both in f
 *   cmd 2>&1 > f   : fd2 -> (what fd1 is now) = terminal, then fd1 -> f => stderr on terminal
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "redirection.h"

/* Opens the file of one redirection with the flags its operator requires. */
static int open_target(const redirection_t *r)
{
    int flags;

    switch (r->type) {
    case REDIR_OUT:    flags = O_WRONLY | O_CREAT | O_TRUNC;  break;
    case REDIR_APPEND: flags = O_WRONLY | O_CREAT | O_APPEND; break;
    case REDIR_IN:     flags = O_RDONLY;                      break;
    default:           errno = EINVAL; return -1;
    }
    /* 0644 is filtered by the process umask, like in a normal shell. */
    return open(r->path, flags, 0644);
}

int apply_redirections(const command_t *cmd)
{
    for (int i = 0; i < cmd->nredirs; i++) {
        const redirection_t *r = &cmd->redirs[i];

        if (r->type == REDIR_DUP) {
            /* N>&M: N becomes a copy of whatever M refers to RIGHT NOW. */
            if (dup2(r->src_fd, r->fd) < 0) {
                fprintf(stderr, "minishell: %d>&%d: %s\n", r->fd, r->src_fd, strerror(errno));
                return -1;
            }
            continue;
        }

        int fd = open_target(r);
        if (fd < 0) {
            fprintf(stderr, "minishell: %s: %s\n", r->path, strerror(errno));
            return -1;
        }

        /* If open() happened to return the wanted number, nothing to move or close. */
        if (fd != r->fd) {
            if (dup2(fd, r->fd) < 0) {
                fprintf(stderr, "minishell: dup2(%d, %d): %s\n", fd, r->fd, strerror(errno));
                close(fd);
                return -1;
            }
            /* The temporary descriptor is no longer needed: r->fd now refers to the file. */
            close(fd);
        }
    }
    return 0;
}
