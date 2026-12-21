/*
 * file_ops.c - Student 3: mylink, mysymlink, myreadlink, mychmod, myumask,
 *              myunlink, unlink_demo.
 *
 * STUB (S0 skeleton): replace with the real implementation.
 * Function signatures are fixed by team contract v1 (include/file_ops.h).
 */
#include <stdio.h>

#include "file_ops.h"

static int not_implemented(const char *name)
{
    fprintf(stderr, "%s: not implemented yet\n", name);
    return 1;
}

int builtin_mylink(int argc, char **argv)      { (void)argc; return not_implemented(argv[0]); }
int builtin_mysymlink(int argc, char **argv)   { (void)argc; return not_implemented(argv[0]); }
int builtin_myreadlink(int argc, char **argv)  { (void)argc; return not_implemented(argv[0]); }
int builtin_mychmod(int argc, char **argv)     { (void)argc; return not_implemented(argv[0]); }
int builtin_myumask(int argc, char **argv)     { (void)argc; return not_implemented(argv[0]); }
int builtin_myunlink(int argc, char **argv)    { (void)argc; return not_implemented(argv[0]); }
int builtin_unlink_demo(int argc, char **argv) { (void)argc; return not_implemented(argv[0]); }
