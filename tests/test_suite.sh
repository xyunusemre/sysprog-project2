#!/usr/bin/env bash
# tests/test_suite.sh - automated test framework (team contract v1).
#
# Usage: make test   (or: bash tests/test_suite.sh after make)
#
# Runs every scenario inside a temporary directory created with mktemp -d,
# never touches the user's files and needs no root privileges.
# Each module adds its scenarios in its own file:
#   tests/t_shell.sh (Student 1), tests/t_dir.sh (Student 2), tests/t_fileops.sh (Student 3)
#
# Provided to the t_*.sh files:
#   ROOT   project root (absolute)        MS     absolute path of ./minishell
#   BENCH  absolute path of ./mycat_bench WORK   temporary working directory
#   run_ms 'cmd1' 'cmd2' ...   feed commands to minishell on stdin, in the current directory
#   pass "T6 name"             record a passing scenario
#   fail "T6 name" "reason"    record a failing scenario
#   check "T6 name" CMD...     pass if CMD succeeds, fail otherwise

set -u
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MS="$ROOT/minishell"
BENCH="$ROOT/mycat_bench"

if [ ! -x "$MS" ]; then
    echo "test_suite: $MS not found, run 'make' first" >&2
    exit 2
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/sysprog_test.XXXXXX")" || exit 2
# Restore permissions first so that directories made unreadable by tests can be removed.
trap 'chmod -R u+rwx "$WORK" 2>/dev/null; rm -rf "$WORK"' EXIT

PASS_COUNT=0
FAIL_COUNT=0
FAILED=()

pass() {
    PASS_COUNT=$((PASS_COUNT + 1))
    printf '[PASS] %s\n' "$1"
}

fail() {
    FAIL_COUNT=$((FAIL_COUNT + 1))
    FAILED+=("$1")
    printf '[FAIL] %s -- %s\n' "$1" "${2:-}"
}

check() {
    local name="$1"
    shift
    if "$@"; then
        pass "$name"
    else
        fail "$name" "condition failed: $*"
    fi
}

run_ms() {
    printf '%s\n' "$@" | "$MS"
}

for t in t_shell.sh t_dir.sh t_fileops.sh; do
    if [ -f "$ROOT/tests/$t" ]; then
        echo "== $t =="
        cd "$WORK" || exit 2
        # shellcheck source=/dev/null
        source "$ROOT/tests/$t"
    fi
done
cd "$ROOT" || exit 2

echo
echo "Summary: $PASS_COUNT passed, $FAIL_COUNT failed"
if [ "$FAIL_COUNT" -gt 0 ]; then
    printf '  failed: %s\n' "${FAILED[@]}"
    exit 1
fi
exit 0
