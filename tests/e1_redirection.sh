#!/usr/bin/env bash
# tests/e1_redirection.sh - Experiment E1 (RQ1 / H4): effect of redirection order.
#
# Usage: make && bash tests/e1_redirection.sh
#
# Independent variable : order (and combination) of redirection operators
# Recorded outcome     : where stdout and stderr end up, and the final file contents
# Held constant        : the command, which writes "OUT" to stdout and then "ERR" to stderr
# Reference            : every scenario is also run with bash; results must match
#
# "terminal" means the shell's own stdout/stderr, which the script captures into
# term_out / term_err to observe them.
#
# Outputs: doc/results/E1.csv and doc/results/E1.md (table for the report).

set -u
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MS="$ROOT/minishell"
RESULTS="$ROOT/doc/results"
RUNS=3

if [ ! -x "$MS" ]; then
    echo "e1: $MS not found, run 'make' first" >&2
    exit 2
fi
mkdir -p "$RESULTS"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/sysprog_e1.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

CMD="sh -c 'echo OUT; echo ERR >&2'"
SCENARIOS=(
    "$CMD > f.txt 2>&1"
    "$CMD 2>&1 > f.txt"
    "$CMD > o.txt 2> e.txt"
    "$CMD 2> e.txt > o.txt"
    "$CMD 2>&1"
    "$CMD 2> f.txt 1>&2"
    "$CMD > f.txt 2> f.txt"
    "$CMD > a.txt > b.txt"
)

# Prints where a marker word ended up: terminal-stdout, terminal-stderr and/or file names.
locate() {
    local word="$1" places=()
    grep -qx "$word" term_out 2>/dev/null && places+=("terminal-stdout")
    grep -qx "$word" term_err 2>/dev/null && places+=("terminal-stderr")
    local f
    for f in *.txt; do
        [ -e "$f" ] || continue
        grep -qx "$word" "$f" && places+=("$f")
    done
    if [ "${#places[@]}" -eq 0 ]; then
        echo "lost (overwritten)"
    else
        local IFS='+'
        echo "${places[*]}"
    fi
}

# Prints the content of every created file, e.g. "f.txt=[OUT\nERR] b.txt=[]".
contents() {
    local f out=""
    for f in *.txt; do
        [ -e "$f" ] || continue
        out+="$f=[$(awk 'NR>1{printf "\\n"} {printf "%s", $0}' "$f")] "
    done
    out="${out% }"
    echo "${out:-(no file)}"
}

# Runs one scenario with one shell in a fresh directory; prints "stdout|stderr|files".
run_one() {
    local shell="$1" sc="$2" dir
    dir="$(mktemp -d "$WORK/run.XXXXXX")"
    (
        cd "$dir" || exit 1
        if [ "$shell" = minishell ]; then
            printf '%s\n' "$sc" | "$MS" > term_out 2> term_err
        else
            bash -c "$sc" > term_out 2> term_err
        fi
        printf '%s|%s|%s\n' "$(locate OUT)" "$(locate ERR)" "$(contents)"
    )
}

csv="$RESULTS/E1.csv"
md="$RESULTS/E1.md"
echo 'id,command,stdout_target,stderr_target,file_contents,runs,consistent,matches_bash' > "$csv"
{
    echo "| # | Command | stdout (OUT) goes to | stderr (ERR) goes to | File contents | Same as bash |"
    echo "|---|---|---|---|---|---|"
} > "$md"

id=0
all_match=1
for sc in "${SCENARIOS[@]}"; do
    id=$((id + 1))
    first="$(run_one minishell "$sc")"
    consistent=yes
    for ((r = 2; r <= RUNS; r++)); do
        [ "$(run_one minishell "$sc")" = "$first" ] || consistent=no
    done
    ref="$(run_one bash "$sc")"
    if [ "$first" = "$ref" ]; then match=yes; else match=no; all_match=0; fi

    IFS='|' read -r so se files <<< "$first"
    short="${sc#"$CMD"}"                       # redirection part only, for readability
    printf '%d,"cmd%s","%s","%s","%s",%d,%s,%s\n' \
        "$id" "$short" "$so" "$se" "$files" "$RUNS" "$consistent" "$match" >> "$csv"
    printf '| %d | `cmd%s` | %s | %s | `%s` | %s |\n' \
        "$id" "$short" "$so" "$se" "$files" "$match" >> "$md"
    if [ "$match" = no ]; then
        echo "E1 scenario $id differs from bash: minishell=[$first] bash=[$ref]" >&2
    fi
done

{
    echo
    echo "cmd = \`$CMD\` (writes OUT to stdout, then ERR to stderr). Each scenario was run $RUNS times with minishell and once with $(bash --version | head -1 | sed 's/ (.*//')."
} >> "$md"

cat "$md"
echo
echo "Saved: $csv, $md"
[ "$all_match" -eq 1 ]
