# tests/t_shell.sh - Student 1: mini-shell and redirection scenarios (PDF 7.1, T1-T5).
# Sourced by tests/test_suite.sh. Uses MS, WORK, run_ms, pass, fail, check.

mkdir -p "$WORK/s1" && cd "$WORK/s1" || return

# ---------------------------------------------------------------- T1
# The child sleeps before printing. If the shell did not wait for it,
# "parent" could appear before "child".
out=$(run_ms "sh -c 'sleep 0.3; echo child'" 'echo parent')
check "T1 external command, shell waits for the child" test "$out" = $'child\nparent'

run_ms 'no_such_command_xyz' 'echo alive' > t1.out 2> t1.err
check "T1 command not found is reported" grep -q 'no_such_command_xyz: command not found' t1.err
check "T1 shell keeps running after an error" test "$(cat t1.out)" = "alive"

# A script without the execute bit: execvp fails with EACCES (also for root).
printf 'echo should-not-run\n' > noexec.sh
chmod 644 noexec.sh
run_ms './noexec.sh' > t1p.out 2> t1p.err
check "T1 permission denied is reported" grep -q 'noexec.sh: Permission denied' t1p.err

# minishell exits with the status of its last command, so child exit codes can be checked.
run_ms 'no_such_command_xyz' 2>/dev/null;      st=$?
check "T1 exit code 127 for command not found" test "$st" -eq 127
run_ms './noexec.sh' 2>/dev/null;              st=$?
check "T1 exit code 126 for permission denied" test "$st" -eq 126
run_ms 'cat < no_such_input.txt' 2>/dev/null;  st=$?
check "T1 exit code 1 when a redirection file cannot be opened" test "$st" -eq 1
run_ms 'sh -c "exit 42"';                      st=$?
check "T1 child exit status is collected by waitpid" test "$st" -eq 42

# ---------------------------------------------------------------- T2
run_ms 'echo test > out.txt' 'echo more >> out.txt'
check "T2 '>' creates and '>>' appends" test "$(cat out.txt)" = $'test\nmore'

run_ms 'echo again > out.txt'
check "T2 '>' truncates an existing file" test "$(cat out.txt)" = "again"

run_ms 'echo first >> new_append.txt'
check "T2 '>>' creates a missing file" test "$(cat new_append.txt 2>/dev/null)" = "first"

# ---------------------------------------------------------------- T3
cp "$ROOT/tests/testdata/input.txt" input.txt
out=$(run_ms 'cat < input.txt')
check "T3 '<' takes stdin from a file" test "$out" = "$(cat "$ROOT/tests/testdata/input.txt")"

run_ms 'cat < input.txt > copy.txt'
check "T3 '<' and '>' together (separate source and target)" cmp -s input.txt copy.txt

# ---------------------------------------------------------------- T4
# ls writes "exists.txt" to stdout and an error about missing.txt to stderr.
# minishell's own stdout/stderr (the "terminal") are captured in *.term_out / *.term_err.
touch exists.txt

run_ms 'ls exists.txt missing.txt > a.txt 2>&1' > a.term_out 2> a.term_err
check "T4a '> f 2>&1': stdout goes to the file"   grep -qx 'exists.txt' a.txt
check "T4a '> f 2>&1': stderr goes to the file"   grep -q 'missing.txt' a.txt
check "T4a '> f 2>&1': nothing on terminal stdout" test ! -s a.term_out
check "T4a '> f 2>&1': nothing on terminal stderr" test ! -s a.term_err

run_ms 'ls exists.txt missing.txt 2>&1 > b.txt' > b.term_out 2> b.term_err
check "T4b '2>&1 > f': only stdout in the file"             test "$(cat b.txt)" = "exists.txt"
check "T4b '2>&1 > f': stderr goes to the old stdout target" grep -q 'missing.txt' b.term_out
check "T4b '2>&1 > f': nothing on terminal stderr"           test ! -s b.term_err

run_ms 'ls exists.txt missing.txt 2> c.err' > c.term_out 2> c.term_err
check "T4c '2> f': stderr goes to the file"      grep -q 'missing.txt' c.err
check "T4c '2> f': stdout stays on the terminal" grep -qx 'exists.txt' c.term_out

# ---------------------------------------------------------------- T5
run_ms "sh -c 'echo to-fd3 >&3' 3> fd3.txt"
check "T5 '3>' redirects descriptor 3" test "$(cat fd3.txt 2>/dev/null)" = "to-fd3"

run_ms "sh -c 'echo to-fd9 >&9' 9> fd9.txt"
check "T5 '9>' redirects descriptor 9" test "$(cat fd9.txt 2>/dev/null)" = "to-fd9"

# ---------------------------------------------------------------- extra checks
out=$(run_ms 'echo "a  b" '"'c d'")
check "X1 quoted text is one argument" test "$out" = "a  b c d"

out=$(run_ms 'echo "a > b" '"'2>&1'")
check "X1 operators inside quotes are plain text" test "$out" = "a > b 2>&1"
check "X1 quoted '>' does not create a file"      test ! -e b

run_ms 'echo attached>attached.txt'
check "X1 operator written without spaces" test "$(cat attached.txt 2>/dev/null)" = "attached"

run_ms 'echo hi >' 'echo "unterminated' 'echo a 2>&' 'echo a | wc' '> only.txt' 'echo still-alive' \
    > x2.out 2> x2.err
check "X2 missing file name is reported"          grep -q "missing file name after '>'" x2.err
check "X2 unterminated quote is reported"         grep -q 'unterminated quote' x2.err
check "X2 incomplete '2>&' is reported"           grep -q "descriptor after '>&'" x2.err
check "X2 unsupported pipe is reported"           grep -q 'pipes (|)' x2.err
check "X2 redirection without command is reported" grep -q 'missing command before redirection' x2.err
check "X2 shell continues after syntax errors"    test "$(cat x2.out)" = "still-alive"

run_ms 'cat < no_such_input.txt' 'echo after' > x3.out 2> x3.err
check "X3 failure to open a file is reported" grep -q 'no_such_input.txt: No such file or directory' x3.err
check "X3 shell continues after open failure" test "$(cat x3.out)" = "after"

# The shell's own stdout must not stay redirected after a redirected command.
out=$(run_ms 'echo hidden > x4.txt' 'echo visible')
check "X4 shell stdout unchanged after a redirection" test "$out" = "visible"

out=$(run_ms '' '   ' 'echo ok')
check "X5 empty lines are ignored" test "$(printf '%s' "$out")" = "ok"

# Temporary descriptors from open() must be closed after dup2(): the redirected
# command must see exactly the same descriptor numbers as an unredirected one.
echo in > in.txt
base=$(run_ms 'ls /proc/self/fd' | tr '\n' ' ')
run_ms 'ls /proc/self/fd < in.txt > x6.txt 2> x6.err'
redir=$(tr '\n' ' ' < x6.txt)
check "X6 no descriptor leak after dup2 (got: $redir)" test "$redir" = "$base"

# A built-in with a redirection runs in a child: its stderr goes to the file and the
# shell's own stderr is untouched afterwards. Works with the stub and the real mydu
# (both print an error for a missing directory).
run_ms 'mydu no_such_dir_xyz 2> x8.err' 'no_such_command_xyz' > x8.out 2> x8.term_err
check "X8 built-in stderr can be redirected"           test -s x8.err
check "X8 shell stderr unchanged after built-in redirection" grep -q 'command not found' x8.term_err

# Regression: with stdin redirected from a regular FILE (not a pipe), a built-in with a
# redirection must not make the shell re-run the following lines.
printf 'mydu no_such_dir_xyz 2> x9.err\necho once\n' > x9_cmds.txt
out=$("$MS" < x9_cmds.txt)
check "X9 commands from a file run exactly once after a redirected built-in" test "$out" = "once"

# A whole session read from a file, using all three modules; the output is compared line by
# line with the expected output (tests/testdata/session.txt, tests/expected/session.txt).
mkdir -p session
(cd session && "$MS" < "$ROOT/tests/testdata/session.txt" > ../session.out 2> ../session.err)
if diff "$ROOT/tests/expected/session.txt" session.out > session.diff && [ ! -s session.err ]; then
    pass "X12 complete session from a file gives the expected output"
else
    fail "X12 complete session from a file gives the expected output" "$(head -5 session.diff session.err)"
fi

# execvp() reports EACCES for a PATH entry it cannot use, even if the command exists nowhere.
# A directory named like the command causes this for every user, also for root.
mkdir -p path_a/cmd_only_dir_xyz path_b
printf '#!/bin/sh\n' > path_b/cmd_noexec_xyz && chmod 644 path_b/cmd_noexec_xyz
out=$(PATH="$PWD/path_a:$PWD/path_b:$PATH"; run_ms 'cmd_only_dir_xyz' 2>&1); st=$?
check "X10 unusable PATH entry still means command not found (127)" \
    test "$st:$out" = "127:minishell: cmd_only_dir_xyz: command not found"
out=$(PATH="$PWD/path_a:$PWD/path_b:$PATH"; run_ms 'cmd_noexec_xyz' 2>&1); st=$?
check "X10 non-executable file in PATH means permission denied (126)" \
    test "$st:$out" = "126:minishell: cmd_noexec_xyz: Permission denied"

# /dev/full accepts open() but fails every write() with ENOSPC.
if [ -c /dev/full ]; then
    run_ms 'mydu > /dev/full' 2> x11.err; st=$?
    check "X11 write error of a redirected built-in is reported, status 1" \
        test "$st:$(cat x11.err)" = "1:minishell: mydu: write error: No space left on device"
    run_ms 'mydu' > /dev/full 2> x11.err; st=$?
    check "X11 write error of a built-in in the shell process is reported" \
        test "$st:$(cat x11.err)" = "1:minishell: mydu: write error: No space left on device"
else
    echo "[SKIP] X11 write errors (/dev/full not available)"
fi

# Write permission denied on the target file (root ignores permission bits, so skip).
if [ "$(id -u)" -ne 0 ]; then
    echo keep > ro.txt
    chmod 444 ro.txt
    run_ms 'echo new > ro.txt' 2> x7.err
    check "X7 open() permission error is reported" grep -q 'ro.txt: Permission denied' x7.err
    check "X7 read-only file is not modified"      test "$(cat ro.txt)" = "keep"
else
    echo "[SKIP] X7 open() permission error (running as root)"
fi
