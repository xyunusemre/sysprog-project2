/*
 * file_ops.h - Student 3: file and link operations.
 * Signatures fixed by team contract v1. Return: 0 ok, 1 runtime error, 2 usage error.
 */
#ifndef FILE_OPS_H
#define FILE_OPS_H

int builtin_mylink(int argc, char **argv);       /* mylink source target */
int builtin_mysymlink(int argc, char **argv);    /* mysymlink target link_name */
int builtin_myreadlink(int argc, char **argv);   /* myreadlink link_name */
int builtin_mychmod(int argc, char **argv);      /* mychmod mode file   (octal, e.g. 640) */
int builtin_myumask(int argc, char **argv);      /* myumask [mask] */
int builtin_myunlink(int argc, char **argv);     /* myunlink file */
int builtin_unlink_demo(int argc, char **argv);  /* unlink_demo file (open + unlink + read via fd) */

#endif /* FILE_OPS_H */
