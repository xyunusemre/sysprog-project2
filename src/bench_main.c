/*
 * bench_main.c - Student 3: entry point of the standalone mycat_bench program,
 *                used by tests/bench.sh so that each method can be timed from outside.
 */
#include "bench.h"

int main(int argc, char **argv) {
    return builtin_mycat_bench(argc, argv);
}
