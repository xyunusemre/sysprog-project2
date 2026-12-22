#!/usr/bin/env bash
# tests/bench.sh - Experiment E4 (RQ4, H1, H2): I/O buffering benchmark.
# Generates a 20 MiB random source file in a temp directory, runs 1 warmup +
# 3 timed runs per variant, verifies output with cmp, and writes doc/results/E4.csv.
#
#   make e4         20 MiB file, all 10 variants            -> doc/results/E4.csv
#   make e4-large   512 MiB file, B and D with 1-64 KiB     -> doc/results/E4_large.csv
#                   (needs about 1 GiB of free space in $TMPDIR, default /tmp)
#
# Optional environment variables: E4_BYTES (source size), E4_OUT (CSV file),
# E4_VARIANTS (e.g. "B:1024 B:8192"; default: all variants).

set -euo pipefail
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BENCH="$ROOT/mycat_bench"
CSV="${E4_OUT:-$ROOT/doc/results/E4.csv}"
BYTES="${E4_BYTES:-$((20 * 1024 * 1024))}"

if [ ! -x "$BENCH" ]; then
    echo "bench.sh: $BENCH not found, run 'make' first" >&2
    exit 2
fi

mkdir -p "$(dirname "$CSV")"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/sysprog_bench.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

SRC="$WORK/src.bin"
DST="$WORK/out.bin"
TFILE="$WORK/time.txt"

echo "Generating random source file of $BYTES bytes..."
head -c "$BYTES" /dev/urandom > "$SRC"

USE_GNU_TIME=0
if [ -x /usr/bin/time ]; then
    USE_GNU_TIME=1
    echo "Timing tool: /usr/bin/time -f \"%e,%U,%S\""
else
    echo "Timing tool: bash builtin time (TIMEFORMAT=\"%R,%U,%S\")"
fi

echo "method,buffer,run,real,user,sys,correct" > "$CSV"

# Variants: "METHOD BUFFER"
VARIANTS=(
    "A 1"
    "B 128"
    "B 1024"
    "B 8192"
    "B 65536"
    "C 1"
    "D 128"
    "D 1024"
    "D 8192"
    "D 65536"
)
if [ -n "${E4_VARIANTS:-}" ]; then
    read -r -a VARIANTS <<< "$E4_VARIANTS"
    VARIANTS=("${VARIANTS[@]/:/ }")
fi

run_once() {
    local method="$1"
    local buf="$2"
    if [ "$method" = "A" ] || [ "$method" = "C" ]; then
        "$BENCH" -m "$method" "$SRC" "$DST"
    else
        "$BENCH" -m "$method" -b "$buf" "$SRC" "$DST"
    fi
}

measure_once() {
    local method="$1"
    local buf="$2"
    if [ "$USE_GNU_TIME" -eq 1 ]; then
        if [ "$method" = "A" ] || [ "$method" = "C" ]; then
            /usr/bin/time -f "%e,%U,%S" -o "$TFILE" "$BENCH" -m "$method" "$SRC" "$DST"
        else
            /usr/bin/time -f "%e,%U,%S" -o "$TFILE" "$BENCH" -m "$method" -b "$buf" "$SRC" "$DST"
        fi
    else
        local TIMEFORMAT="%R,%U,%S"
        if [ "$method" = "A" ] || [ "$method" = "C" ]; then
            { time "$BENCH" -m "$method" "$SRC" "$DST"; } 2> "$TFILE"
        else
            { time "$BENCH" -m "$method" -b "$buf" "$SRC" "$DST"; } 2> "$TFILE"
        fi
    fi
}

for entry in "${VARIANTS[@]}"; do
    read -r method buf <<< "$entry"
    echo "Running Method $method (buffer=$buf B): 1 warmup + 3 runs..."

    # Warm-up run (not recorded)
    run_once "$method" "$buf"

    for run in 1 2 3; do
        measure_once "$method" "$buf"
        timing="$(tr -d ' \r\n' < "$TFILE")"
        if cmp -s "$SRC" "$DST"; then
            correct="PASS"
        else
            correct="FAIL"
        fi
        echo "${method},${buf},${run},${timing},${correct}" >> "$CSV"
    done
done

echo ""
echo "Done! Results written to: $CSV"
echo ""
echo "=== Environment Info (for report) ==="
uname -a
lscpu | grep -E 'Model name|CPU\(s\):|Architecture' || true
df -T "$WORK" | tail -n 1
gcc --version | head -n 1
