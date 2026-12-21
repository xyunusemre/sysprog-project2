/*
 * dir_manager.h - Student 2: directory listing and recursive size analysis.
 * Signatures fixed by team contract v1. Return: 0 ok, 1 runtime error, 2 usage error.
 */
#ifndef DIR_MANAGER_H
#define DIR_MANAGER_H

int builtin_myls(int argc, char **argv);   /* myls [-F] [dir]   (default ".") */
int builtin_mydu(int argc, char **argv);   /* mydu [-n] [dir]   (-n: hard-link tracking off) */

#endif /* DIR_MANAGER_H */
