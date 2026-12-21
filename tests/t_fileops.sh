#!/usr/bin/env bash
# tests/t_fileops.sh - Student 3 automated tests (T8, T9, T10).
# Sourced by tests/test_suite.sh; uses MS, BENCH, WORK, run_ms, pass, fail.

mkdir -p "$WORK/s3" && cd "$WORK/s3" || exit 2

# ---------------------------------------------------------------------------
# T8: mylink, mysymlink, myreadlink, mychmod, myumask, myunlink
# ---------------------------------------------------------------------------

# T8a: mylink creates hard link (same inode, link count == 2)
printf 'hello hardlink\n' > orig.txt
run_ms 'mylink orig.txt hard.txt' >/dev/null 2>&1
ino_orig=$(stat -c '%i %h' orig.txt 2>/dev/null || echo "")
ino_hard=$(stat -c '%i %h' hard.txt 2>/dev/null || echo "")
if [ -n "$ino_orig" ] && [ "$ino_orig" = "$ino_hard" ] && [ "${ino_orig##* }" = "2" ]; then
    pass "T8 mylink same inode and nlink=2"
else
    fail "T8 mylink same inode and nlink=2" "orig='$ino_orig' hard='$ino_hard'"
fi

# T8b: mysymlink + myreadlink (regular target and dangling target)
out_rl=$(run_ms 'mysymlink orig.txt sym.txt' 'myreadlink sym.txt' 2>/dev/null)
if [ -L sym.txt ] && [ "$out_rl" = "orig.txt" ]; then
    pass "T8 mysymlink and myreadlink"
else
    fail "T8 mysymlink and myreadlink" "got='$out_rl'"
fi

out_dangle=$(run_ms 'mysymlink does_not_exist.txt dangle.lnk' 'myreadlink dangle.lnk' 2>/dev/null)
if [ -L dangle.lnk ] && [ "$out_dangle" = "does_not_exist.txt" ]; then
    pass "T8 mysymlink dangling link"
else
    fail "T8 mysymlink dangling link" "got='$out_dangle'"
fi

# T8c: mychmod 600
touch perm.txt
run_ms 'mychmod 600 perm.txt' >/dev/null 2>&1
mode_perm=$(stat -c '%a' perm.txt 2>/dev/null || echo "")
if [ "$mode_perm" = "600" ]; then
    pass "T8 mychmod sets 600"
else
    fail "T8 mychmod sets 600" "got mode '$mode_perm'"
fi

# T8d: myumask 077 persists in shell and masks newly created file to 600
run_ms 'myumask 077' 'echo secret > umask_test.txt' >/dev/null 2>&1
mode_umask=$(stat -c '%a' umask_test.txt 2>/dev/null || echo "")
if [ "$mode_umask" = "600" ]; then
    pass "T8 myumask 077 affects new file (600)"
else
    fail "T8 myumask 077 affects new file (600)" "got mode '$mode_umask'"
fi

# T8e: myunlink removes directory entry and decrements nlink
run_ms 'myunlink hard.txt' >/dev/null 2>&1
nlink_after=$(stat -c '%h' orig.txt 2>/dev/null || echo "")
if [ ! -e hard.txt ] && [ "$nlink_after" = "1" ]; then
    pass "T8 myunlink removes entry and nlink=1"
else
    fail "T8 myunlink removes entry and nlink=1" "nlink_after='$nlink_after'"
fi

# ---------------------------------------------------------------------------
# T9: unlink_demo (file removed from directory, still readable via open fd)
# ---------------------------------------------------------------------------
printf 'persist_via_fd_12345' > demo_target.txt
out_demo=$(run_ms 'unlink_demo demo_target.txt' 2>/dev/null)
if [ ! -e demo_target.txt ] \
   && printf '%s\n' "$out_demo" | grep -q 'name removed from directory' \
   && printf '%s\n' "$out_demo" | grep -q 'st_nlink=0' \
   && printf '%s\n' "$out_demo" | grep -q 'persist_via_fd_12345'; then
    pass "T9 unlink_demo unlinked name + readable via open fd"
else
    fail "T9 unlink_demo unlinked name + readable via open fd" "out='$out_demo'"
fi

# ---------------------------------------------------------------------------
# T10: mycat_bench (all 10 variants PASS + identical content)
# ---------------------------------------------------------------------------
# Use a 16 KiB binary file so T10 stays fast during 'make test' (Method A = 1 B syscalls).
head -c 16384 /dev/urandom > bench_src.bin
out_bench=$(run_ms 'mycat_bench bench_src.bin bench_out' 2>/dev/null)
rc_bench=$?
pass_lines=$(printf '%s\n' "$out_bench" | grep -c 'PASS' || true)
fail_lines=$(printf '%s\n' "$out_bench" | grep -c 'FAIL' || true)

cmp_ok=1
for suf in A B128 B1024 B8192 B65536 C D128 D1024 D8192 D65536; do
    if ! cmp -s bench_src.bin "bench_out.$suf"; then
        cmp_ok=0
        break
    fi
done

if [ "$rc_bench" -eq 0 ] && [ "$pass_lines" -eq 10 ] && [ "$fail_lines" -eq 0 ] && [ "$cmp_ok" -eq 1 ]; then
    pass "T10 mycat_bench all 10 variants PASS and match source"
else
    fail "T10 mycat_bench all 10 variants PASS and match source" "rc=$rc_bench pass=$pass_lines fail=$fail_lines cmp=$cmp_ok"
fi