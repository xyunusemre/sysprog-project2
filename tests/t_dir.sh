# tests/t_dir.sh - Student 2: myls -F and mydu scenarios (PDF 7.1, T6-T7).
# Sourced by tests/test_suite.sh. Uses MS, WORK, run_ms, pass, fail, check.

mkdir -p "$WORK/s2" && cd "$WORK/s2" || return

# Total in bytes printed by mydu; arguments are passed on to mydu.
du_bytes() { run_ms "mydu $*" 2>/dev/null | sed -n 's/^total: \([0-9]*\) bytes.*/\1/p'; }

# One counter from the second output line, e.g.: du_field files tree
du_field() {
    local field="$1"
    shift
    run_ms "mydu $*" 2>/dev/null | sed -n "s/.*$field: \([0-9]*\).*/\1/p"
}

# Creates a file of exactly N bytes.
make_file() { head -c "$2" /dev/zero > "$1"; }

# ---------------------------------------------------------------- T6
mkdir ls ls/subdir
echo text > ls/regular.txt
printf '#!/bin/sh\n' > ls/script.sh && chmod 755 ls/script.sh
echo x > ls/group_exec && chmod 610 ls/group_exec
echo x > ls/Upper
echo x > "ls/with space"
echo x > ls/.hidden
ln -s regular.txt ls/link_file
ln -s subdir ls/link_dir
ln -s script.sh ls/link_exec
ln -s nowhere ls/link_dangling
mkfifo ls/pipe

expected='Upper
group_exec*
link_dangling@
link_dir@
link_exec@
link_file@
pipe
regular.txt
script.sh*
subdir/
with space'
out=$(run_ms 'myls -F ls')
check "T6 directory gets '/'"                        grep -qx 'subdir/' <<< "$out"
check "T6 executable regular file gets '*'"          grep -qx 'script.sh\*' <<< "$out"
check "T6 regular file gets no suffix"               grep -qx 'regular.txt' <<< "$out"
check "T6 link to a directory gets '@', not '/'"     grep -qx 'link_dir@' <<< "$out"
check "T6 link to an executable gets '@', not '*'"   grep -qx 'link_exec@' <<< "$out"
check "T6 dangling link gets '@'"                    grep -qx 'link_dangling@' <<< "$out"
check "T6 complete output is sorted, hidden files are skipped" test "$out" = "$expected"

out=$(run_ms 'myls ls')
check "T6 without -F there are no suffixes" test "$out" = "$(tr -d '/@*' <<< "$expected")"
out=$(run_ms 'cd ls' 'myls -F')
check "T6 default directory is '.'" test "$out" = "$expected"
mkdir ls_empty
out=$(run_ms 'myls -F ls_empty'); st=$?
check "T6 empty directory prints nothing" test "$st:$out" = "0:"

run_ms 'myls no_such_dir' 'echo alive' > t6.out 2> t6.err
check "T6 missing directory is reported"  grep -q 'myls: no_such_dir: No such file or directory' t6.err
check "T6 shell continues after the error" test "$(cat t6.out)" = "alive"
run_ms 'myls -x' 2>/dev/null; st=$?
check "T6 unknown option returns 2" test "$st" -eq 2

# ---------------------------------------------------------------- T7
# tree/            a.bin 1000    a_link (hard link to a.bin)    .hidden 7
# tree/sub/        b.bin 2500    a_again (hard link to a.bin)
# tree/sub/deep/   c.bin 70000   empty 0
mkdir -p tree/sub/deep
make_file tree/a.bin 1000
make_file tree/.hidden 7
make_file tree/sub/b.bin 2500
make_file tree/sub/deep/c.bin 70000
: > tree/sub/deep/empty
plain=$((1000 + 7 + 2500 + 70000))

check "T7 nested directories, no hard links"            test "$(du_bytes tree)" = "$plain"
check "T7 without hard links -n gives the same total"   test "$(du_bytes -n tree)" = "$plain"

ln tree/a.bin tree/a_link
ln tree/a.bin tree/sub/a_again
check "T7 hard links are counted once"                  test "$(du_bytes tree)" = "$plain"
check "T7 with -n every hard link is counted"           test "$(du_bytes -n tree)" = "$((plain + 2 * 1000))"
check "T7 number of skipped hard links"                 test "$(du_field 'hard links skipped' tree)" = 2
check "T7 number of files (directory entries)"          test "$(du_field files tree)" = 7
check "T7 number of directories"                        test "$(du_field directories tree)" = 3

reference=$(find tree -type f -printf '%D:%i %s\n' | sort -u | awk '{s += $2} END {print s}')
check "T7 total equals the value computed with find"    test "$(du_bytes tree)" = "$reference"
out=$(run_ms 'cd tree' 'mydu' | head -1)
check "T7 default directory and unit conversion"        test "$out" = "total: 73507 bytes (71.78 KiB)"
mkdir big && make_file big/f 3145728
check "T7 MiB is used for larger totals"                grep -q '(3.00 MiB)' <<< "$(run_ms 'mydu big')"

# Links to a parent directory would be an endless loop if they were followed.
ln -s .. tree/sub/loop
ln -s /etc tree/outside
check "T7 symbolic links are not followed"              test "$(du_bytes tree)" = "$plain"
ln -s tree start_link
check "T7 a link given as the starting point is followed" test "$(du_bytes start_link)" = "$plain"

# st_size is the logical size: a sparse file has a size but almost no blocks.
mkdir sparse && truncate -s 1M sparse/hole
check "T7 logical size of a sparse file"                test "$(du_bytes sparse)" = 1048576

# With only 16 descriptors a walk that keeps parents open would fail at depth 60.
mkdir -p "chain/$(printf 'd/%.0s' {1..60})"
out=$(ulimit -n 16; run_ms 'mydu chain' 2>&1)
check "T7 deep tree with a limit of 16 descriptors"     grep -q 'directories: 61,.*errors: 0' <<< "$out"

run_ms 'mydu no_such_dir' 2> t7.err; st=$?
check "T7 missing directory is reported, status 1" \
    test "$st:$(cat t7.err)" = "1:mydu: no_such_dir: No such file or directory"
run_ms 'mydu tree/a.bin' 2> t7.err; st=$?
check "T7 a file as argument is reported, status 1" \
    test "$st:$(cat t7.err)" = "1:mydu: tree/a.bin: Not a directory"
run_ms 'mydu a b' 2>/dev/null; st=$?
check "T7 too many arguments return 2" test "$st" -eq 2

# Permission errors: root ignores permission bits, so these are skipped for root.
if [ "$(id -u)" -ne 0 ]; then
    mkdir -p locked/closed locked/open noexec
    make_file locked/closed/secret 500
    make_file locked/open/f 300
    make_file noexec/f 10
    chmod 000 locked/closed
    chmod 600 noexec                      # names can be read, lstat() is refused
    run_ms 'mydu locked' > perm.out 2> perm.err; st=$?
    check "T7 unreadable directory is reported"        grep -q 'mydu: locked/closed: Permission denied' perm.err
    check "T7 the rest of the tree is still counted"   grep -q '^total: 300 bytes' perm.out
    check "T7 errors are counted, status 1"            test "$st:$(grep -c 'errors: 1$' perm.out)" = "1:1"
    run_ms 'myls -F noexec' > perm.out 2> perm.err; st=$?
    check "T6 lstat() failure is reported, name still listed" \
        test "$st:$(cat perm.out):$(cat perm.err)" = "1:f:myls: noexec/f: Permission denied"
    chmod 700 locked/closed noexec
else
    echo "[SKIP] T6/T7 permission errors (running as root)"
fi
