/*
 * bench_main.c - Student 3: entry point of the standalone mycat_bench program.
 *
 * The benchmark is also available inside minishell as a built-in; the standalone
 * binary exists so that each method can be timed externally, e.g.
 *   /usr/bin/time -f "%e,%U,%S" ./mycat_bench -m B -b 8192 src.bin out.bin
 */
#include "bench.h"

int main(int argc, char **argv)
{
    return builtin_mycat_bench(argc, argv);
}
