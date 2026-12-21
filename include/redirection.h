/*
 * redirection.h - Student 1: applying redirections with open()/dup2()/close().
 */
#ifndef REDIRECTION_H
#define REDIRECTION_H

#include "shell.h"

/* Applies cmd->redirs from left to right to the CURRENT process.
 * Must only be called in the child process after fork(), so that the
 * shell's own standard descriptors are never changed.
 * Returns 0 on success, -1 on failure (error message already printed). */
int apply_redirections(const command_t *cmd);

#endif /* REDIRECTION_H */
