# SysProg Project 2 - Custom Mini-Shell and File System Analysis Tool
#
#   make / make all  -> builds ./minishell and ./mycat_bench
#   make test        -> builds, then runs tests/test_suite.sh
#   make e1          -> runs experiment E1 (redirection order)
#   make e2, make e3 -> runs experiments E2 (traversal) and E3 (inode tracking)
#   make clean       -> removes object files, binaries and temporary outputs
#
# New .c files under src/ are picked up automatically (wildcard).
# src/bench_main.c holds the main() of the standalone mycat_bench program,
# so it is excluded from minishell.

CC       := gcc
CFLAGS   := -std=c11 -D_XOPEN_SOURCE=700 -Wall -Wextra -Wpedantic -Iinclude -g
DEPFLAGS := -MMD -MP

SRC_ALL   := $(wildcard src/*.c)
SRC_SHELL := $(filter-out src/bench_main.c,$(SRC_ALL))
OBJ_SHELL := $(SRC_SHELL:src/%.c=build/%.o)
OBJ_BENCH := build/bench.o build/bench_main.o

all: minishell mycat_bench

minishell: $(OBJ_SHELL)
	$(CC) $(CFLAGS) -o $@ $^

mycat_bench: $(OBJ_BENCH)
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

build:
	mkdir -p build

test: all
	bash tests/test_suite.sh

# Experiment E1 (RQ1/H4): writes doc/results/E1.csv and doc/results/E1.md
e1: all
	bash tests/e1_redirection.sh

# Experiments E2 (RQ2) and E3 (RQ3/H3): write E2.* and E3.* to doc/results/
e2: all
	bash tests/e2_traversal.sh

e3: all
	bash tests/e3_inode.sh

clean:
	rm -rf build minishell mycat_bench

.PHONY: all test e1 e2 e3 clean

-include $(wildcard build/*.d)
