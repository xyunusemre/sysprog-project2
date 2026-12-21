#!/usr/bin/env bash
# tests/e2_traversal.sh - Experiment E2 (RQ2): traversal time of mydu.
#
# Usage: make e2   (needs bash 5 and about 200 MB of free space in $TMPDIR or /tmp)
#
# Part A  independent variable: number of files (0 to 50000, spread over 100 directories)
#         held constant       : 101 directories, depth 1, file size 100 bytes
# Part B  independent variable: depth (1 to 1000)
#         held constant       : 1001 directories, 1000 files (one in each), file size 100 bytes
#         1000 directories are arranged as 1000/depth chains of the given depth.
# Part C  boundary case: a chain deeper than the longest path the kernel accepts (PATH_MAX)
#
# Measured: real time of LOOPS mydu commands in one minishell process, divided by LOOPS, so
# the start of minishell hardly counts. One unmeasured run first (warm cache), then RUNS runs.
#
# Outputs: doc/results/E2.csv, doc/results/E2.md

set -u
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MS="$ROOT/minishell"
RESULTS="$ROOT/doc/results"
RUNS=5
LOOPS=10

if [ ! -x "$MS" ]; then
    echo "e2: $MS not found, run 'make' first" >&2
    exit 2
fi
mkdir -p "$RESULTS"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/sysprog_e2.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 2

head -c 100 /dev/zero > block

# make_flat NAME FILES: 100 directories that share FILES files equally
make_flat() {
    local d
    for ((d = 0; d < 100; d++)); do
        mkdir -p "$1/d$d"
        [ "$2" -eq 0 ] || (cd "$1/d$d" && split -b 100 -a 4 -d <(head -c $(($2)) /dev/zero) f)
    done
}

# make_chains NAME DEPTH: 1000/DEPTH chains of DEPTH directories, one file in each directory
make_chains() {
    local c i
    mkdir "$1"
    for ((c = 0; c < 1000 / $2; c++)); do
        (
            cd "$1" && mkdir "c$c" && cd "c$c" && cp "$WORK/block" f
            for ((i = 1; i < $2; i++)); do
                mkdir d && cd d && cp "$WORK/block" f
            done
        )
    done
}

# Real time in milliseconds of one mydu call (mean of LOOPS calls).
measure() {
    local cmds start end
    cmds="$(for ((i = 0; i < LOOPS; i++)); do echo "mydu $1"; done)"
    start=$EPOCHREALTIME
    "$MS" <<< "$cmds" > /dev/null
    end=$EPOCHREALTIME
    awk -v a="$start" -v b="$end" -v n="$LOOPS" 'BEGIN { printf "%.3f", (b - a) * 1000 / n }'
}

csv="$RESULTS/E2.csv"
md="$RESULTS/E2.md"
echo 'part,variable,value,mode,files,directories,errors,run1_ms,run2_ms,run3_ms,run4_ms,run5_ms,mean_ms,min_ms,max_ms' > "$csv"
{
    echo "| Part | Varied | Inode tracking | Files | Directories | Errors | Run 1 | Run 2 | Run 3 | Run 4 | Run 5 | Mean (ms) |"
    echo "|---|---|---|---|---|---|---|---|---|---|---|---|"
} > "$md"

# run_case PART VARIABLE VALUE TREE
run_case() {
    local mode opt counts files dirs errors times stats r
    for mode in on off; do
        opt=""
        [ "$mode" = on ] || opt="-n "
        counts="$("$MS" <<< "mydu $opt$4" | tail -1)"        # also warms the cache
        files="$(sed 's/^files: \([0-9]*\).*/\1/' <<< "$counts")"
        dirs="$(sed 's/.*directories: \([0-9]*\).*/\1/' <<< "$counts")"
        errors="$(sed 's/.*errors: \([0-9]*\).*/\1/' <<< "$counts")"
        times=()
        for ((r = 0; r < RUNS; r++)); do
            times+=("$(measure "$opt$4")")
        done
        stats="$(printf '%s\n' "${times[@]}" | sort -n |
            awk '{ s += $1; if (NR == 1) lo = $1; hi = $1 } END { printf "%.3f %.3f %.3f", s / NR, lo, hi }')"
        (IFS=,; echo "$1,$2,$3,$mode,$files,$dirs,$errors,${times[*]},${stats// /,}") >> "$csv"
        printf '| %s | %s = %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | **%s** |\n' \
            "$1" "$2" "$3" "$mode" "$files" "$dirs" "$errors" "${times[@]}" "${stats%% *}" >> "$md"
    done
}

for n in 0 1000 5000 10000 20000 50000; do
    make_flat "flat$n" "$n"
    run_case A files "$n" "flat$n"
done
for d in 1 10 100 1000; do
    make_chains "deep$d" "$d"
    run_case B depth "$d" "deep$d"
done

# Part C: 3000 nested directories. Path names grow by 2 characters per level.
# They are made in two halves, because one path of this length would be refused.
half="$(printf 'd/%.0s' {1..1500})"
mkdir -p "long/$half" && (cd "long/$half" && mkdir -p "$half")
out="$("$MS" <<< 'mydu long' 2> long.err)"
{
    echo
    echo "Part C, 3000 nested directories: \`$(tail -1 <<< "$out")\`, message: \`...$(tail -c 40 long.err | tr -d '\n')\`"
    echo
    echo "Environment: $(uname -sr), $(. /etc/os-release && echo "$PRETTY_NAME"), $(gcc --version | head -1)," \
         "$(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2 | sed 's/^ *//')," \
         "file system of the test data: $(df -T . | awk 'NR == 2 { print $2 }')."
    echo "Each run is the mean of $LOOPS mydu calls in one minishell process, output sent to /dev/null."
} >> "$md"

cat "$md"
echo
echo "Saved: $csv, $md"
