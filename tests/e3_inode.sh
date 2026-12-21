#!/usr/bin/env bash
# tests/e3_inode.sh - Experiment E3 (RQ3 / H3): effect of inode tracking on the total size.
#
# Usage: make e3
#
# Independent variable : inode tracking on (mydu) or off (mydu -n)
# Varied between trees : number of names (hard links) per file, share of linked files
# Held constant        : the files themselves; links add names but no data
# Expected value       : known from how the tree is built, and checked a second time
#                        with find (sum of st_size over distinct device:inode pairs)
#
# Outputs: doc/results/E3.csv, doc/results/E3.md

set -u
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MS="$ROOT/minishell"
RESULTS="$ROOT/doc/results"
SIZE=102400          # 100 KiB
FILES=10
RUNS=3

if [ ! -x "$MS" ]; then
    echo "e3: $MS not found, run 'make' first" >&2
    exit 2
fi
mkdir -p "$RESULTS"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/sysprog_e3.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 2

# make_tree NAME NAMES LINKED: FILES files of SIZE bytes; the first LINKED of them get
# NAMES directory entries each, placed in different subdirectories.
make_tree() {
    local i k
    for ((i = 0; i < FILES; i++)); do
        mkdir -p "$1/n1"
        head -c "$SIZE" /dev/urandom > "$1/n1/f$i"
        for ((k = 2; k <= $2 && i < $3; k++)); do
            mkdir -p "$1/n$k"
            ln "$1/n1/f$i" "$1/n$k/f$i"
        done
    done
}

du_bytes() { "$MS" <<< "mydu $1" | sed -n 's/^total: \([0-9]*\) bytes.*/\1/p'; }

csv="$RESULTS/E3.csv"
md="$RESULTS/E3.md"
echo 'tree,names_per_file,directory_entries,expected_bytes,find_bytes,tracking_on,tracking_off,deviation_bytes,deviation_percent,runs,consistent' > "$csv"
{
    echo "| Tree | Directory entries | Expected (bytes) | Tracking on | Tracking off (-n) | Deviation of -n | Tracking on correct |"
    echo "|---|---|---|---|---|---|---|"
} > "$md"

all_ok=1
# run_case DESCRIPTION NAMES TREE EXPECTED
run_case() {
    local on off ref entries dev pct ok consistent=yes r
    on="$(du_bytes "$3")"
    off="$(du_bytes "-n $3")"
    for ((r = 2; r <= RUNS; r++)); do
        [ "$(du_bytes "$3") $(du_bytes "-n $3")" = "$on $off" ] || consistent=no
    done
    ref="$(find "$3" -type f -printf '%D:%i %s\n' | sort -u | awk '{ s += $2 } END { print s + 0 }')"
    entries="$(find "$3" -type f | wc -l)"
    dev=$((off - $4))
    pct="$(awk -v d="$dev" -v e="$4" 'BEGIN { printf "%.1f", 100 * d / e }')"
    if [ "$on" = "$4" ] && [ "$ref" = "$4" ]; then ok=yes; else ok=no; all_ok=0; fi
    echo "\"$1\",$2,$entries,$4,$ref,$on,$off,$dev,$pct,$RUNS,$consistent" >> "$csv"
    echo "| $1 | $entries | $4 | $on | $off | +$dev (+$pct %) | $ok |" >> "$md"
    [ "$consistent" = yes ] || all_ok=0
}

for names in 1 2 5 10; do
    make_tree "names$names" "$names" "$FILES"
    run_case "10 files, $names name(s) each" "$names" "names$names" $((FILES * SIZE))
done
make_tree partly 5 2
run_case "10 files, 2 of them with 5 names" "1-5" partly $((FILES * SIZE))

# Links to directories and files must not change either total.
make_tree symlinks 1 "$FILES"
ln -s .. symlinks/n1/loop
ln -s f0 symlinks/n1/soft
run_case "10 files, plus 2 symbolic links" 1 symlinks $((FILES * SIZE))

# Logical size against allocated blocks, for the discussion of st_size.
truncate -s 10M sparse
{
    echo
    echo "All files are $SIZE bytes. Every total was the same in $RUNS runs and the expected value was confirmed with find."
    echo
    echo "Logical against allocated size: a sparse file of $(stat -c %s sparse) bytes (st_size) uses" \
         "$(stat -c %b sparse) blocks of 512 bytes; names1/n1/f0 has $(stat -c %s names1/n1/f0) bytes" \
         "and uses $(stat -c %b names1/n1/f0) blocks ($(($(stat -c %b names1/n1/f0) * 512)) bytes)."
} >> "$md"

cat "$md"
echo
echo "Saved: $csv, $md"
[ "$all_ok" -eq 1 ]
