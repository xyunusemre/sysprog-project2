# SysProg Project 2: Custom Mini-Shell and File System Analysis Tool

Sakarya University, Software Engineering, System Programming 2026-2027 Fall, Term Project 2.

| Member | Module |
|---|---|
| Yunus Emre Kahraman (B221202026) | Student 1: mini-shell and redirection |
| Taha Dervişoğlu (B221202066) | Student 2: directory and inode analysis |
| Efe Akıncı (B231202069) | Student 3: file operations and benchmark |

## Requirements

Linux with `gcc`, `make` and `bash`; no external library. Python 3 with matplotlib and Chrome or Chromium are needed only to redraw the charts and to rebuild the report.

## Build

```sh
make          # builds ./minishell and ./mycat_bench
make test     # builds, then runs tests/test_suite.sh
make clean    # removes build/, minishell, mycat_bench
```

Compiled with `gcc -std=c11 -D_XOPEN_SOURCE=700 -Wall -Wextra -Wpedantic` and no warnings.

## Run

```sh
./minishell
minishell> echo hello > out.txt
minishell> cat < out.txt
hello
minishell> exit
```

When standard input is not a terminal, no prompt is printed, so commands can be piped in:
`printf 'echo hi\n' | ./minishell`. At end of input (Ctrl-D) or `exit`, minishell exits
with the status of the last command.

Exit statuses of commands: 127 = command not found, 126 = cannot execute (e.g. permission
denied), 1 = a redirection file could not be opened, 2 = syntax error, 128+N = killed by signal N.

## Supported commands

- External commands, run with `fork()` + `execvp()` and waited for with `waitpid()`.
- Shell commands: `exit [N]`, `cd [dir]`.
- Built-ins: see the table below.
- Arguments are split on blanks; text in `'...'` or `"..."` is a single argument.

| Built-in | Effect |
|---|---|
| `myls [-F] [dir]` | sorted file names; `-F` adds `/` directory, `@` symbolic link, `*` executable |
| `mydu [-n] [dir]` | total logical size; hard links are counted once, with `-n` every time |
| `mylink source target` | creates a hard link |
| `mysymlink target link_name` | creates a symbolic link |
| `myreadlink link_name` | prints the target of a symbolic link |
| `mychmod mode file` | changes the permission bits (octal, e.g. `640`) |
| `myumask [mask]` | shows or changes the creation mask of the shell and its effect on new files |
| `myunlink file` | removes a name |
| `unlink_demo file` | **deletes** the file and shows that it stays readable through an open descriptor |
| `mycat_bench source target` | copies with all 10 variants to `target.A`, `target.B128`, ... and verifies them |
| `mycat_bench -m A\|B\|C\|D [-b BYTES] source target` | one variant, for timing from outside |

## Redirection

| Operator | Meaning |
|---|---|
| `> f` | stdout to f (create / truncate) |
| `>> f` | stdout appended to f |
| `< f` | stdin from f |
| `2> f` | stderr to f |
| `2>&1` | stderr to wherever stdout points at that moment |
| `N> f` | descriptor N (0-9) to f |

Redirections are applied from left to right, in the child process, before `execvp()`:

- `cmd > out.txt 2>&1`: stdout and stderr both go to `out.txt`.
- `cmd 2>&1 > out.txt`: stderr goes to the old stdout (the terminal), stdout goes to `out.txt`.

## Tests

`make test` runs all scenarios in a temporary directory and prints PASS/FAIL for each one.
Scenarios are named after the minimum test list of the assignment (T1-T10); extra checks are named X1, X2, ...

| File | Scenarios |
|---|---|
| `tests/t_shell.sh` | T1-T5: command execution, `>`, `>>`, `<`, `2>&1` order, `3>`/`9>`; X1-X12: quoting, syntax errors, exit codes, descriptor leaks, built-in redirection, `PATH` lookup, write errors, a complete session |
| `tests/t_dir.sh` | T6-T7: `myls -F` suffixes and order; `mydu` totals with and without hard links, links to parents, deep trees, permission errors |
| `tests/t_fileops.sh` | T8-T10: links, chmod/umask, unlink, benchmark (correct copies, recorded measurements, same source and target) |

`tests/testdata/` holds the input files and `tests/expected/` the expected output. `tests/testdata/session.txt` is a short
session that uses all three modules; it can also be run by hand in an empty directory:
`/path/to/minishell < /path/to/tests/testdata/session.txt`.

## Experiments

| Command | Experiment | Output |
|---|---|---|
| `make e1` | E1: redirection order (RQ1/H4), compared with bash | `doc/results/E1.csv`, `doc/results/E1.md` |
| `make e2` | E2: traversal time against number of files and depth (RQ2) | `doc/results/E2.csv`, `doc/results/E2.md` |
| `make e3` | E3: total size with and without inode tracking (RQ3/H3) | `doc/results/E3.csv`, `doc/results/E3.md` |
| `make e4` | E4: copy time of the four methods against buffer size (RQ4/H1/H2), 20 MiB file, 3 runs; method A takes several minutes | `doc/results/E4.csv` |
| `make e4-large` | E4 follow-up: large buffers with a 512 MiB file; needs 1 GiB in `$TMPDIR` | `doc/results/E4_large.csv` |

The charts are drawn with `python3 doc/results/plot_s2.py` (E2, E3) and `python3 doc/results/plot_s3.py` (E4); both need matplotlib.

## Report

The technical report is `doc/Project_Report.pdf`. It is assembled from the member sections `doc/section_s1.md`, `doc/section_s2.md`, `doc/section_s3.md`, the shared parts in `doc/report/shared.md` and the member names in the table at the top of this file. After a change in any of them, rebuild it with `python3 doc/report/build_report.py` (standard library only; uses Chrome or Chromium to print the PDF).

## Known limitations

- Pipes, `&`, `;`, job control, variable expansion and globbing are not supported.
- In `N>`, N is a single digit (0-9). Escape sequences inside quotes are not interpreted.
- `cd` does not accept redirections.
- A built-in with redirections runs in a child process, so `myumask` changes the shell's mask only when called without redirections.
- `myls` does not show hidden files. `mydu` reports paths longer than 4096 bytes as errors.
- Ctrl-C terminates the shell (no signal handling).
