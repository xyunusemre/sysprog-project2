/*
 * bench.h - Student 3: I/O buffering benchmark.
 * Signature fixed by team contract v1. Return: 0 ok, 1 runtime error, 2 usage error.
 *
 *   mycat_bench source target                    -> all 10 variants + verification table
 *   mycat_bench -m A|B|C|D [-b BYTES] src dst    -> a single variant (for external timing)
 */
#ifndef BENCH_H
#define BENCH_H

int builtin_mycat_bench(int argc, char **argv);

#endif /* BENCH_H */
