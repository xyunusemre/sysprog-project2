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

# The mask is shown together with its effect; directories are masked from 0777.
out_mask=$(run_ms 'myumask 027' 'mkdir masked_dir' 'myumask' 2>/dev/null)
if [ "$(stat -c '%a' masked_dir 2>/dev/null)" = "750" ] \
   && [ "$(printf '%s\n' "$out_mask" | sed -n 3p)" = "umask: 0027" ] \
   && [ "$(printf '%s\n' "$out_mask" | sed -n 4p)" = "effect: new files 0666 -> 0640, new directories 0777 -> 0750" ]; then
    pass "T8 myumask shows the mask and its effect, directory created with 750"
else
    fail "T8 myumask shows the mask and its effect, directory created with 750" "out='$out_mask'"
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

# Another hard link keeps the file alive: the last step must not claim that it is released.
printf 'two names' > two_a.txt && ln two_a.txt two_b.txt
out_demo=$(run_ms 'unlink_demo two_a.txt' 2>/dev/null)
if [ ! -e two_a.txt ] && [ "$(cat two_b.txt)" = "two names" ] \
   && printf '%s\n' "$out_demo" | grep -q 'inode stays: 1 other hard link' \
   && ! printf '%s\n' "$out_demo" | grep -q 'can now be reclaimed'; then
    pass "T9 unlink_demo with a second hard link: inode stays"
else
    fail "T9 unlink_demo with a second hard link: inode stays" "out='$out_demo'"
fi

# ---------------------------------------------------------------------------
# T10: mycat_bench (all 10 variants PASS + identical content)
# ---------------------------------------------------------------------------
# A small file keeps T10 fast (Method A needs two system calls per byte). It is larger than
# the largest buffer and not a multiple of any buffer size, so every method also has to
# handle a short last read. The 20 MiB file is used in the experiment (tests/bench.sh).
head -c 200003 /dev/urandom > bench_src.bin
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

# The experiment script must record every measurement: 10 variants x 3 runs, each with
# numeric real, user and system time and a correct copy. Runs on a small file here and
# writes to the test directory, so doc/results/E4.csv is not touched.
mkdir -p e4
if E4_BYTES=100003 E4_OUT="$PWD/e4/E4.csv" bash "$ROOT/tests/bench.sh" > e4/log.txt 2>&1; then
    rows=$(grep -cE '^[ABCD],[0-9]+,[123],[0-9]+\.[0-9]+,[0-9]+\.[0-9]+,[0-9]+\.[0-9]+,PASS$' e4/E4.csv)
    total=$(wc -l < e4/E4.csv)
else
    rows=0; total=0
fi
if [ "$rows" -eq 30 ] && [ "$total" -eq 31 ]; then
    pass "T10 measurement results are recorded (10 variants x 3 runs)"
else
    fail "T10 measurement results are recorded (10 variants x 3 runs)" "valid rows=$rows lines=$total"
fi

# Copying a file onto itself must be refused before the target is opened (O_TRUNC).
cp bench_src.bin self.bin && ln self.bin self_link.bin
run_ms 'mycat_bench -m B -b 8192 self.bin self.bin' 2> self1.err; rc1=$?
run_ms 'mycat_bench -m D -b 8192 self.bin self_link.bin' 2> self2.err; rc2=$?
if [ "$rc1:$rc2" = "1:1" ] && cmp -s bench_src.bin self.bin \
   && grep -q 'are the same file' self1.err && grep -q 'are the same file' self2.err; then
    pass "T10 source and target being the same file is refused, source unchanged"
else
    fail "T10 source and target being the same file is refused, source unchanged" "rc=$rc1:$rc2"
fi
