# Student 2: Directory and Inode Analysis

*Report section of Student 2 (Taha Dervişoğlu, B221202066). Subsection numbers follow the report structure in Section 9 of the assignment; they are merged into the shared report.*

## 2. Technical background (directory part)

- **A directory is a table of names.** Each entry connects a name to an inode number. The inode holds the metadata (type, permissions, size, link count) and the location of the data, but not the name.
- **opendir() / readdir() / closedir()** read this table one entry at a time. The order is decided by the file system and is not alphabetical. `readdir()` returns `NULL` both at the end and on an error, so `errno` is set to 0 before each call and checked afterwards. The returned name may be overwritten by the next call and must be copied if it is needed later.
- **stat() and lstat()** fill a `struct stat`. For a symbolic link, `stat()` describes the target, `lstat()` the link itself.
- **Hard link:** a second name for the same inode. All names are equal, and `st_nlink` counts them. **Symbolic link:** a separate inode whose content is a path; it may point to a directory, to a parent directory, or to nothing.
- **An inode number is unique only within one file system.** The pair (`st_dev`, `st_ino`) is therefore needed to identify a file.
- **st_size** is the logical size in bytes. **st_blocks** counts the allocated 512-byte blocks. The two differ, for example, for sparse files.

## 4. Design decisions

**Listing (`myls`).** All names are read and copied with `strdup()` into an array that grows with `realloc()`; the directory is then closed, the names are sorted with `qsort()` and `strcmp()` (byte order, so capital letters come before small letters), and printed. The type is found with `lstat()`, because `stat()` would show a link to a directory as a directory and would fail for a dangling link. The suffixes are `/` for a directory, `@` for a symbolic link and `*` for a regular file with any execute bit set. If `lstat()` fails, the error is reported and the name is still listed without a suffix. Names that start with `.` are hidden, as in `ls`.

**Walk without recursion (`mydu`).** The program keeps a stack of directory paths. It takes one path, reads this directory completely, stores the paths of its subdirectories on the stack, and closes the directory before the next one is opened. Only one `DIR*` is open at any time, whatever the depth. A recursive version that keeps the parents open needs one descriptor per level. Test T7 walks a tree with 61 directories under a limit of 16 descriptors.

**Inode tracking.** Every regular file is looked up by (`st_dev`, `st_ino`) in a set. If the pair is new, its size is added; otherwise the entry is another name of a file that was already counted. The set is a hash table with open addressing that is doubled when it is half full, so a lookup takes constant time on average, while a plain array would have to be searched completely for each file. A second set stores the directories, so that no directory is read twice. `mydu -n` switches off the tracking of files only; directories are always tracked, because this protects against cycles.

**Symbolic links.** Inside the tree, `lstat()` is used and links are not followed; a link to a parent directory would otherwise be an endless loop. Only the starting point is examined with `stat()`: if the user names a link as the start, its target is analysed.

**What is counted.** The total is the sum of `st_size` of regular files. The size of directories, links and special files is not included. Hidden files are counted.

**Errors and memory.** An error in `opendir()`, `readdir()` or `lstat()` is printed with the path, counted, and the walk continues; the exit status is then 1. If memory runs out, no total is printed, because it would be wrong. Path buffers are allocated with the exact length, so a path cannot overflow. All tests also pass in a build with `-fsanitize=address,undefined`, which reported no leak and no invalid memory access.

## 5. Experimental method: E2 and E3

**E2 (RQ2): How does traversal behaviour change as the number of files and the depth increase?**

- **Part A, independent variable:** number of files, 0 to 50 000. **Held constant:** 101 directories, depth 1, 100-byte files.
- **Part B, independent variable:** depth, 1 to 1000. **Held constant:** 1000 files and 1001 directories. The 1000 directories are arranged as 1000/depth chains, so only the shape of the tree changes and not its size.
- **Part C, boundary case:** 3000 nested directories, a path longer than Linux accepts.
- **Recorded outcome:** real time of one traversal, number of files, directories and errors; each case with and without inode tracking.
- **Measurement:** bash reads its clock (`EPOCHREALTIME`) before and after one minishell process that runs 10 `mydu` commands with the output sent to `/dev/null`; the time is divided by 10. It includes the start of minishell (divided by 10) and the whole traversal. One unmeasured run comes first, so the metadata is already in memory (warm cache). Each case is measured 5 times.

**E3 (RQ3, H3): What deviation arises when hard links are not tracked?**

- **Hypothesis (H3):** without hard-link tracking the total may be inflated by double counting.
- **Independent variable:** inode tracking on (`mydu`) or off (`mydu -n`), on trees with 1, 2, 5 and 10 names per file.
- **Held constant:** 10 files of 100 KiB. Links add names but no data, so the correct total is always 1 024 000 bytes.
- **Correctness check:** the expected value is also computed with `find`, as the sum of sizes over distinct device and inode pairs. Every case is run 3 times.

**Environment:** Intel Core i5-1335U, Linux 6.18 (WSL2), Debian 13 container, gcc 14.2.0, test data on the overlay file system of the container. **Tools:** `make e2`, `make e3`.

## 6. Results

**Table E2.1.** Mean real time of one traversal (5 runs; all runs are in `doc/results/E2.csv`).

| Part | Files | Directories | Depth | Tracking on (ms) | Tracking off (ms) | Errors |
|---|---|---|---|---|---|---|
| A | 0 | 101 | 1 | 0.79 | 1.12 | 0 |
| A | 1 000 | 101 | 1 | 2.12 | 2.10 | 0 |
| A | 5 000 | 101 | 1 | 11.70 | 11.41 | 0 |
| A | 10 000 | 101 | 1 | 23.12 | 21.24 | 0 |
| A | 20 000 | 101 | 1 | 47.66 | 44.68 | 0 |
| A | 50 000 | 101 | 1 | 126.25 | 112.27 | 0 |
| B | 1 000 | 1 001 | 1 | 8.48 | 8.53 | 0 |
| B | 1 000 | 1 001 | 10 | 9.68 | 10.08 | 0 |
| B | 1 000 | 1 001 | 100 | 19.71 | 18.33 | 0 |
| B | 1 000 | 1 001 | 1000 | 181.59 | 183.66 | 0 |

![Traversal time](results/E2.png)

**Figure E2.1.** Real time of one traversal in ms against (a) the number of files and (b) the depth (logarithmic axis). Points are means of 5 runs, bars show the fastest and the slowest run.

In part C, `mydu` read 2046 of the nested directories, reported one error (`File name too long`) and ended normally with status 1.

**Table E3.1.** Computed total in bytes. The expected value is 1 024 000 in every row.

| Tree (10 files of 100 KiB) | Directory entries | Tracking on | Tracking off | Deviation of tracking off |
|---|---|---|---|---|
| 1 name per file | 10 | 1 024 000 | 1 024 000 | 0 |
| 2 names per file | 20 | 1 024 000 | 2 048 000 | +100 % |
| 5 names per file | 50 | 1 024 000 | 5 120 000 | +400 % |
| 10 names per file | 100 | 1 024 000 | 10 240 000 | +900 % |
| 2 of the 10 files with 5 names | 18 | 1 024 000 | 1 843 200 | +80 % |
| 1 name per file, plus 2 symbolic links | 10 | 1 024 000 | 1 024 000 | 0 |

![Effect of inode tracking](results/E3.png)

**Figure E3.1.** Computed total in MiB with and without inode tracking, against the number of names per file.

All 3 runs gave the same totals, and `find` confirmed the expected value. The automated tests T6 and T7 pass (`make test`).

## 7. Discussion

**RQ2, number of files.** The time grows almost linearly (Table E2.1, Figure E2.1a): from 5 000 to 50 000 files (10 times as many), it grows from 11.7 ms to 126.3 ms (10.8 times). This is about 2.2 to 2.5 µs per file, mainly one `lstat()` and one `readdir()` entry each. The slightly higher cost per file in the largest tree may come from the processor caches, because more metadata has to be read; this was not measured separately.

**RQ2, depth.** With the same number of files and directories (Figure E2.1b), a depth of 1000 takes 21 times as long as a depth of 1 (181.6 ms against 8.5 ms), while a depth of 10 costs only about 1 ms more. The reason is the use of full paths: for every `lstat()` and `opendir()`, the kernel resolves the path from its beginning, so an object at depth *d* costs *d* lookups. In a single chain the sum of these lookups grows with the square of the depth. Depth therefore matters little in ordinary trees and dominates in extremely deep ones. The number of errors stayed 0 until the path was longer than the kernel accepts (`PATH_MAX`, 4096 bytes), which is the limit of this design.

**Cost of tracking.** At 50 000 files, tracking added 14 ms (12 %). In the smaller trees the difference is within the variation between runs, and for the empty tree the version without tracking was even slower, which shows the size of the measurement noise at about 1 ms. Correct totals are therefore cheap.

**H3 is supported.** Without tracking, the total was too large in every tree with hard links (Table E3.1, Figure E3.1). The deviation is the sum of *size × (names − 1)* over all files, which gives +100 %, +400 % and +900 % for 2, 5 and 10 names. Without hard links both totals are equal, so the deviation comes only from double counting. Symbolic links did not change either total, because they are not followed.

**Logical and allocated size.** A sparse file of 10 485 760 bytes (`st_size`) used 0 blocks in our test, while a normal 100 KiB file used 200 blocks (102 400 bytes). `mydu` reports the logical size; it answers how much data the files contain, not how much space deleting them would free.

## Limitations

- Times were measured in a container on WSL2 with a warm cache. A first run that reads the metadata from the disk would be slower, and the values should not be transferred to other systems.
- Paths longer than `PATH_MAX` are reported as errors and their content is missing from the total. Opening directories relative to a descriptor (`openat()`) would avoid this but was not covered in the course.
- If files are changed during the walk, the total may mix old and new states.
- Hidden files are not shown by `myls`, and there is no option to show them. A directory whose name starts with `-` must be written as `./-name`.
