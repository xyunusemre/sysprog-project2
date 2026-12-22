# Student 1: Mini-Shell and Redirection

*Report section of Student 1 (Yunus Emre Kahraman, B221202026). Subsection numbers follow the report structure in Section 9 of the assignment; they are merged into the shared report.*

## 2. Technical background (shell part)

- **fork()** creates a child that is a copy of the shell. The child receives a copy of the descriptor table; each entry points to the same *open file description* (file, offset and status flags) as in the parent.
- **execvp()** replaces the program image of the child and searches `PATH`. The descriptor table survives `exec`, so redirections prepared before `execvp()` are seen by the new program. `execvp()` only returns on failure.
- **waitpid()** blocks the parent until the child terminates and returns its status (`WIFEXITED`/`WEXITSTATUS`, `WIFSIGNALED`/`WTERMSIG`). Waiting also removes the finished child from the process table, so no zombie remains.
- **dup2(old, new)** makes `new` refer to the same open file description as `old`, closing `new` first if it was open. It copies what `old` refers to *at that moment*; later changes to `old` do not affect `new`. This is the reason why the order of redirections matters (RQ1).
- **open()** is used with `O_WRONLY|O_CREAT|O_TRUNC` for `>`, `O_WRONLY|O_CREAT|O_APPEND` for `>>` and `O_RDONLY` for `<`. The mode `0644` is reduced by the process umask.

## 3. System architecture

```
stdin --getline()--> shell_loop --> parse_line --> command_t { argv[], redirs[] (in written order) }
                                         |
          exit / cd  <-------------------+   run in the shell process
          built-in, no redirection <-----+   run in the shell process (built-in table)
          external command, or     <-----+   fork()
          built-in with redirection              child : apply_redirections() -> execvp() / built-in -> exit
                                                  parent: waitpid() -> exit status
```

| Module | Files | Owner |
|---|---|---|
| Read loop, parser, process management | `src/main.c`, `src/shell.c`, `include/shell.h` | Student 1 |
| Redirection | `src/redirection.c`, `include/redirection.h` | Student 1 |
| `myls`, `mydu` | `src/dir_manager.c`, `include/dir_manager.h` | Student 2 |
| Link and permission commands | `src/file_ops.c`, `include/file_ops.h` | Student 3 |
| Copy benchmark | `src/bench.c`, `src/bench_main.c`, `include/bench.h` | Student 3 |

All built-ins share one signature, `int builtin_xxx(int argc, char **argv)`, and are registered in a single table in `shell.c`. The shell is the only module that knows about the others, so each module can be developed and tested separately.

## 4. Design decisions

**Process model.** Every external command runs in its own child created with `fork()`; the parent waits for it with `waitpid()` before reading the next line. A built-in without redirections runs inside the shell process, which is required for commands that must change the shell's own state (`exit`, `cd`, `myumask`). A built-in *with* redirections runs in a child, so that the shell's standard descriptors are never changed. The cost of this choice is that a state change made by such a built-in (for example `myumask 077 > f`) is lost when the child exits; this is documented as a limitation.

**Parsing.** A hand-written tokenizer splits the line on blanks and removes quotes: text inside `'...'` or `"..."` forms one argument, and operator characters inside quotes are ordinary text. Outside quotes it recognises `[N]>`, `[N]>>`, `[N]<` and `[N]>&M`, where N and M are single digits; an operator may be written attached to its word (`>out.txt`). Redirections are removed from the argument list and stored in an array **in the order they were written**, because that order is part of their meaning. Incomplete or invalid syntax (missing file name, unterminated quote, `2>&` without a descriptor, a redirection without a command) and the unsupported operators `|`, `&` and `;` produce a specific message; the line is discarded with status 2 and the shell continues.

**Applying redirections.** `apply_redirections()` runs in the child, after `fork()` and before `execvp()`, and processes the array from left to right. A file redirection is `open()` → `dup2(fd, N)` → `close(fd)`: the temporary descriptor is closed because N now refers to the same file, and leaving it open would leak it into the executed program. If `open()` happens to return N itself, no `dup2()` or `close()` is needed. `N>&M` is a single `dup2(M, N)`. If `open()` or `dup2()` fails, the child prints the path and the reason and exits with status 1, so the command never runs with only part of its redirections applied.

**Errors and exit statuses.** `execvp()` failures are reported with the command name: `ENOENT` as "command not found" (status 127), other errors such as `EACCES` with `strerror()` (status 126). These are the values bash uses, so the results can be compared. `execvp()` also returns `EACCES` when a `PATH` directory cannot be searched although the command exists nowhere; the shell therefore checks whether `PATH` contains such a file and otherwise reports "command not found", as bash does (test X10). `printf()` in a built-in only fills a buffer, so the shell checks the final `fflush()` and turns a write error, such as a full disk, into a message and status 1 (test X11). A child killed by a signal gives 128 + signal number. At end of input minishell exits with the status of its last command, which lets the test script check exit codes.

**Resource management.** The line buffer of `getline()` is reused and freed once at exit; the `command_t` of every line, including every error path of the parser, is released by `free_command()`. `fflush(NULL)` is called before every `fork()` so that text still in the parent's stdio buffers is not copied into the child and printed twice. A built-in that runs in a child flushes only stdout and stderr and leaves with `_exit()`: with `exit()`, glibc would also clean up stdin and, when stdin is a regular file (`./minishell < cmds.txt`), move the file offset that parent and child share back to the child's read position, so the parent would run the following lines again (regression test X9). The build produces no warnings with `-Wall -Wextra -Wpedantic`, valgrind reports no leaks, and test X6 checks that a redirected command sees exactly the same descriptors as an unredirected one (no leaked temporaries).

**Non-interactive use.** The prompt is printed only when standard input is a terminal (`isatty(0)`). Commands can therefore be piped into minishell, which is how the automated tests and experiment E1 drive it.

## 5. Experimental method: E1 (RQ1, H4)

- **Research question (RQ1):** How does the order in which redirection operators are applied affect the targets of standard output and standard error?
- **Hypothesis (H4):** `command > file 2>&1` and `command 2>&1 > file` send the output to different targets, because redirections are applied from left to right.
- **Independent variable:** the order and combination of redirection operators (8 scenarios, Table E1.1).
- **Recorded outcome:** where the standard-output text and the standard-error text end up, and the final content of every file.
- **Held constant:** the command `sh -c 'echo OUT; echo ERR >&2'`, which always writes `OUT` to stdout first and then `ERR` to stderr; an empty, fresh directory for every run; the same machine.
- **Observation of the "terminal":** the script captures the shell's own stdout and stderr into files, so that output which would appear on the terminal can be checked.
- **Reference:** each command line is also run with GNU bash 5.2.21; the minishell result must be identical.
- **Repetitions:** every scenario is run 3 times with minishell to check that the result is deterministic.
- **Tool:** `make e1` (`tests/e1_redirection.sh`), which writes `doc/results/E1.csv` and `doc/results/E1.md`.
- **Environment:** virtual machine with 2 CPUs (Intel Xeon @ 2.10 GHz), Linux 6.18.44, ext4 file system, gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0, GNU bash, version 5.2.21(1)-release. E1 checks behaviour, not speed, so the result does not depend on the hardware.

## 6. Results: E1

**Table E1.1.** Targets of stdout and stderr for each redirection order (`cmd = sh -c 'echo OUT; echo ERR >&2'`).

| # | Command | stdout (OUT) goes to | stderr (ERR) goes to | File contents | Same as bash |
|---|---|---|---|---|---|
| 1 | `cmd > f.txt 2>&1` | f.txt | f.txt | `f.txt=[OUT\nERR]` | yes |
| 2 | `cmd 2>&1 > f.txt` | f.txt | terminal-stdout | `f.txt=[OUT]` | yes |
| 3 | `cmd > o.txt 2> e.txt` | o.txt | e.txt | `e.txt=[ERR] o.txt=[OUT]` | yes |
| 4 | `cmd 2> e.txt > o.txt` | o.txt | e.txt | `e.txt=[ERR] o.txt=[OUT]` | yes |
| 5 | `cmd 2>&1` | terminal-stdout | terminal-stdout | (no file) | yes |
| 6 | `cmd 2> f.txt 1>&2` | f.txt | f.txt | `f.txt=[OUT\nERR]` | yes |
| 7 | `cmd > f.txt 2> f.txt` | lost (overwritten) | f.txt | `f.txt=[ERR]` | yes |
| 8 | `cmd > a.txt > b.txt` | b.txt | terminal-stderr | `a.txt=[] b.txt=[OUT]` | yes |

All 8 scenarios gave the same result in all 3 runs and matched bash. The automated tests T1-T5 and the extra checks X1-X12 pass (`make test`).

**Table E1.2.** Descriptor table step by step for scenarios 1 and 2 (`tty` = the terminal inherited from the shell).

| Step | Scenario 1: `> f.txt 2>&1` | Scenario 2: `2>&1 > f.txt` |
|---|---|---|
| start | fd1 → tty, fd2 → tty | fd1 → tty, fd2 → tty |
| 1st operator | `> f.txt`: fd1 → f.txt | `2>&1`: fd2 → (fd1 now) = tty |
| 2nd operator | `2>&1`: fd2 → (fd1 now) = f.txt | `> f.txt`: fd1 → f.txt |
| result | stdout and stderr in f.txt | stdout in f.txt, stderr on the terminal |

## 7. Discussion

**H4 is supported.** Scenarios 1 and 2 contain the same two operators and give different results (Table E1.1). Table E1.2 shows why: `2>&1` is a `dup2(1, 2)` that copies what descriptor 1 refers to *at the moment it is applied*. In scenario 1, descriptor 1 already points to the file; in scenario 2 it still points to the terminal, and the later `> f.txt` changes only descriptor 1.

**Order matters only when operators depend on each other.** Scenarios 3 and 4 give the same result in both orders, because each operator opens its own file for a different descriptor. Order changes the result when a later operator copies a descriptor (`N>&M`) or redirects the same descriptor again.

**Shared offset versus separate open() calls.** In scenarios 1 and 6, both descriptors share one open file description created by a single `open()` and copied with `dup2()`, so they share the file offset: `ERR` is written after `OUT` and nothing is lost. In scenario 7, the file is opened twice; the two open file descriptions have separate offsets that both start at 0 because of `O_TRUNC`. `ERR\n` is written at offset 0 over `OUT\n`, which has the same length, so the standard-output text is lost. This explains why `2>&1` is the correct way to collect both streams in one file.

**Every redirection is executed.** In scenario 8, stdout finally points to `b.txt`, but `a.txt` is still created and truncated, because the first operator was also applied. Only the last redirection of a descriptor determines where the output goes, but all of them have side effects.

## Limitations

- Pipes, background execution, `;`, job control, variable expansion and globbing are outside the scope and are rejected or not interpreted.
- Descriptor numbers in `N>` and `N>&M` are single digits. Operators such as `&>`, `<>` and here-documents are not supported. Quotes do not interpret escape sequences.
- A built-in with redirections runs in a child, so state changes it makes do not reach the shell; `cd` does not accept redirections.
- There is no signal handling: Ctrl-C terminates the shell as well as the running command.
- E1 uses one command whose writes are unbuffered and ordered (OUT, then ERR). With a program that buffers its stdout, the order of lines in a shared file could differ even with the same redirections.
