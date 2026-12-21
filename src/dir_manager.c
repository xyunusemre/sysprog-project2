/*
 * dir_manager.c - Student 2: myls -F and mydu.
 *
 * STUB (S0 skeleton): replace with the real implementation.
 * Function signatures are fixed by team contract v1 (include/dir_manager.h).
 */
#include <stdio.h>

#include "dir_manager.h"

static int not_implemented(const char *name)
{
    fprintf(stderr, "%s: not implemented yet\n", name);
    return 1;
}

int builtin_myls(int argc, char **argv)
{
    (void)argc;
    return not_implemented(argv[0]);
}

int builtin_mydu(int argc, char **argv)
{
    (void)argc;
    return not_implemented(argv[0]);
}
