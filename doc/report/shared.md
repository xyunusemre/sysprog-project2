<!-- part: intro -->
## 1. Problem definition and objective

A command shell and the tools that inspect a file system are built from a small set of operating system services: processes, file descriptors, directories and inodes. This project implements these services in one C program for Linux, `minishell`, and examines their behaviour with measurements instead of assumptions.

The project addresses four system programming problems:

- **Running commands and redirecting their streams.** A command is executed in a child process, and its standard descriptors are connected to files without changing the descriptors of the shell itself (Student 1).
- **Reading directory trees correctly.** Directories of any depth are listed and summed, symbolic links are identified without being followed, and files with several hard links are counted once (Student 2).
- **Managing links and permissions.** Hard links, symbolic links, permission bits, the creation mask and the effect of `unlink()` on an open file are demonstrated with built-in commands (Student 3).
- **Choosing an I/O strategy.** Four copy methods based on system calls and on the standard C library are compared at different buffer sizes (Student 3).

Each problem is connected to a research question (RQ1-RQ4) and, where the assignment gives one, to a hypothesis (H1-H4). The objective is a warning-free, tested program whose design decisions are justified and whose hypotheses are supported or rejected by the data in Sections 5-7.

<!-- part: background -->
## 2. Technical background

This section explains only the system calls and concepts that the program uses. Each part covers the calls of one module.

<!-- part: architecture -->
## 3. System architecture

`minishell` is one executable built from five modules (Table 1). The shell module reads and parses the command line and is the only module that knows the others. All built-in commands have the same signature, `int builtin_xxx(int argc, char **argv)`, and return 0 on success, 1 on a runtime error and 2 on a usage error. They are registered in one table in `shell.c`. The header files and these return values were fixed as a team contract before the work was divided, so that each module could be developed and tested separately.

**Table 1.** Modules, files and owners.

| Module | Files | Owner |
|---|---|---|
| Read loop, parser, process management | `src/main.c`, `src/shell.c`, `include/shell.h` | Student 1 |
| Redirection | `src/redirection.c`, `include/redirection.h` | Student 1 |
| `myls`, `mydu` | `src/dir_manager.c`, `include/dir_manager.h` | Student 2 |
| `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, `unlink_demo` | `src/file_ops.c`, `include/file_ops.h` | Student 3 |
| Copy benchmark (`mycat_bench`) | `src/bench.c`, `src/bench_main.c`, `include/bench.h` | Student 3 |

**Data flow.** Figure 1 shows the path of one command line. A built-in command without redirections runs inside the shell process, because some built-ins (`cd`, `exit`, `myumask`) must change the state of the shell. Every external command, and every built-in with redirections, runs in a child process, so the descriptors of the shell are never changed.

```
stdin --getline()--> shell_loop --> parse_line --> command_t { argv[], redirs[] (in written order) }
                                         |
          exit / cd  <-------------------+   run in the shell process
          built-in, no redirection <-----+   run in the shell process (built-in table)
          external command, or     <-----+   fork()
          built-in with redirection              child : apply_redirections() -> execvp() / built-in -> exit
                                                  parent: waitpid() -> exit status
```

**Figure 1.** Data flow of one command line in `minishell`.

**Responsibilities.** Table 2 lists what each member implemented and which research question each member investigated. The Makefile, the README, the automated test script and this report are joint work.

**Table 2.** Task allocation.

| Member | Implementation | Research questions | Experiments |
|---|---|---|---|
| {S1} | Parser, `fork()`/`execvp()`/`waitpid()`, `dup2()`, operators `>`, `>>`, `<`, `2>`, `N>`, `N>&M` | RQ1, H4 | E1 |
| {S2} | `myls -F`, `mydu`, `mydu -n`, inode sets, walk without recursion | RQ2, RQ3, H3 | E2, E3 |
| {S3} | Link, permission and unlink commands, four-method copy benchmark | RQ4, H1, H2 | E4 |

**Build and tests.** `make` builds `minishell` and the standalone `mycat_bench` with `-std=c11 -Wall -Wextra -Wpedantic` and produces no warnings; `make clean` removes all build output. `make test` runs `tests/test_suite.sh`, which creates a temporary directory, drives `minishell` through its standard input and prints PASS or FAIL for each check. Input and expected output are stored in `tests/testdata/` and `tests/expected/`. It covers the ten minimum scenarios of the assignment (T1-T10) and further checks of error handling, descriptor leaks and boundary cases: 95 checks, all passing, without root rights. The suite also passes in a build with `-fsanitize=address,undefined`. The experiments are run with `make e1`, `make e2`, `make e3`, `make e4` and `make e4-large`, which write their raw data to `doc/results/`.

<!-- part: design -->
## 4. Design decisions

<!-- part: method -->
## 5. Experimental method

The four experiments follow the same rules. The independent variable, the recorded outcome and the conditions held constant are stated for each experiment. Table 3 lists the research questions and the hypotheses as they were given in the assignment; the hypotheses were not assumed to be true, and Section 7 decides each one from the data. All runs that are compared with each other were made on the same machine, with the same file system and the same test data, which every script generates itself in a temporary directory. The machines differ between the experiments, and E4 has a follow-up on a second machine; each subsection names its environment, and times from different machines are never compared.

**Table 3.** Research questions, hypotheses and experiments.

| Code | Question or hypothesis | Experiment |
|---|---|---|
| RQ1 | How does the order in which redirection operators are applied affect the targets of standard output and standard error? | E1 |
| H4 | `command > file 2>&1` and `command 2>&1 > file` send the output to different targets, because redirections are applied from left to right. | E1 |
| RQ2 | How does traversal behaviour change as the number of files and the depth of the directory tree increase? | E2 |
| RQ3 | What deviation arises in the computed total file size when hard links are not tracked? | E3 |
| H3 | The total computed without hard-link tracking may be inflated by double counting when a file has more than one directory entry. | E3 |
| RQ4 | What performance difference exists between system-call-based and standard-C-library-based copying methods? | E4 |
| H1 | Copying with one byte per `read()`/`write()` takes longer than copying with buffered system calls. | E4 |
| H2 | A larger `read()`/`write()` buffer improves performance at first, but the improvement does not continue at the same rate. | E4 |

<!-- part: results -->
## 6. Results

<!-- part: discussion -->
## 7. Discussion

Table 4 summarises the decision on each hypothesis; the subsections below interpret the measurements behind it.

**Table 4.** Summary of the hypotheses.

| Hypothesis | Experiment | Result | Main evidence |
|---|---|---|---|
| H1: byte-level system calls are slower than buffered system calls | E4 | Supported | 37.6 s for 1 B against 0.39 s for 128 B and 0.010 s for 64 KiB |
| H2: larger buffers help, but with diminishing returns | E4 | Supported | 512 MiB: -43 % from 1 to 8 KiB, only -14 % from 8 to 64 KiB |
| H3: without hard-link tracking the total is inflated | E3 | Supported | +100 %, +400 %, +900 % for 2, 5, 10 names per file; 0 without hard links |
| H4: `> f 2>&1` and `2>&1 > f` send output to different targets | E1 | Supported | stderr in the file against stderr on the terminal; identical to bash |

<!-- part: limitations -->
### 7.4 Limitations

<!-- part: conclusion -->
## 8. Conclusion and future work

The project shows that the behaviour of a shell and of file system tools follows directly from a few kernel rules, and that these rules can be measured. Three lessons stand out. First, a descriptor copy made with `dup2()` takes the target that the source has at that moment, so the order of redirections is part of their meaning (E1). Second, an inode, not a name, identifies a file: a tool that counts names counts hard-linked data several times (E3), and a walk that follows symbolic links can loop forever. Third, the cost of I/O is dominated by the number of system calls: copying 20 MiB one byte per call took 37.6 s, while 128-byte buffers already reduced this to 0.39 s; beyond 8 KiB, larger buffers gained little, and the stdio buffer removed most of this cost even for one-byte calls (E4).

The tests were as important as the code. Comparing every redirection scenario with bash, cross-checking every `mydu` total with `find`, and verifying every copy with `cmp` turned the hypotheses into checked results.

Possible extensions beyond the core scope:

- **Shell:** pipes (`pipe()` with two children), background jobs, signal handling so that Ctrl-C stops only the running command, and descriptor numbers with more than one digit.
- **Directory analysis:** opening directories relative to a descriptor (`openat()`, `fstatat()`) to remove the `PATH_MAX` limit and the cost of resolving long paths; a parallel walk; reporting allocated size (`st_blocks`) next to logical size.
- **Benchmark:** cold-cache runs that read from the disk, and copies that include `fsync()`, so that the cost of the storage device is measured as well.
