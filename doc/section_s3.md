# Student 3: File Operations and I/O Buffering Benchmark

**Author:** Efe Akıncı (B231202069)  
**Module:** `src/file_ops.c`, `src/bench.c`, `src/bench_main.c`, `tests/t_fileops.sh`, `tests/bench.sh`  
**Research Question & Hypotheses:** RQ4, H1, H2

---

## 1. File, Link, and Permission Operations

The file operations module (`src/file_ops.c`) implements seven shell built-ins built on POSIX system calls:

* **Hard links vs. Symbolic links (`mylink`, `mysymlink`, `myreadlink`):**  
  `mylink` invokes `link(2)` to create a new directory entry referencing the same inode as the source file, incrementing `st_nlink`. Both names are equal peers pointing to the same underlying data blocks. In contrast, `mysymlink` invokes `symlink(2)` to allocate a distinct inode whose payload is the target path string; the target does not need to exist at creation time (dangling symlinks are permitted). `myreadlink` reads the stored target string via `readlink(2)`. Because `readlink(2)` does not NUL-terminate its output and silently truncates when the return value equals the buffer size, `builtin_myreadlink` starts with a 256-byte heap buffer and doubles it via `realloc()` until `len < cap`, appends `'\0'`, and frees the buffer on every exit path.
* **Permissions and Creation Mask (`mychmod`, `myumask`):**  
  `mychmod` parses a strict octal mode string with `strtol(..., 8)` (rejecting non-octal input or values above `07777`) and applies it via `chmod(2)`. `myumask` uses `umask(2)` to query or update the process file mode creation mask. Because POSIX provides no read-only `umask` query, calling `myumask` without arguments reads and immediately restores the mask (`m = umask(0); umask(m);`). The command also prints the effect of the mask on new files and directories. When called without redirections, `myumask` executes directly in the parent shell process so the updated mask persists for subsequent file creations (e.g., `myumask 077` masks `0666` down to `0600`).
* **Unlink Semantics (`myunlink`, `unlink_demo`):**  
  `unlink(2)` removes a directory entry and decrements the inode's link count (`st_nlink`), rather than immediately erasing file data. The kernel reclaims the inode and data blocks only when both `st_nlink == 0` **and** the open file descriptor reference count drops to zero. `unlink_demo` demonstrates this distinction step by step: it opens the file with `open(2)`, records `st_nlink` via `fstat(2)`, calls `unlink(2)`, verifies with `access(path, F_OK)` (`ENOENT`) that the name is gone from the directory, shows via `fstat(fd)` (`st_nlink=0`) and `/proc/self/fd/<fd>` (`(deleted)`) that the inode remains alive, reads the full content through `lseek(fd, 0, SEEK_SET)` and `read(2)`, and finally releases the resource with `close(fd)`. If another hard link exists, `st_nlink` stays above 0 and the last step reports that the inode is kept.

---

## 2. I/O Buffering Benchmark Design (Experiment E4)

To investigate **RQ4** (*What performance difference exists between system-call-based and standard-C-library-based copying methods?*), `src/bench.c` implements four copy methods:

* **Method A (Byte-level syscalls):** `read(fd, &c, 1)` and `write(fd, &c, 1)`.
* **Method B (Buffered syscalls):** `read()`/`write()` with dynamically allocated buffers of 128 B, 1 KiB, 8 KiB, and 64 KiB. Short writes are completed in a loop via `write_all()`.
* **Method C (Character-level stdio):** `fgetc()`/`fputc()` using an `int` variable so `EOF` (`-1`) is never confused with byte `0xFF`.
* **Method D (Buffered stdio):** `fread()`/`fwrite()` with the same four buffer sizes.

Every run recreates the destination file (`O_WRONLY | O_CREAT | O_TRUNC`, mode `0644` for syscalls; `"wb"` for stdio). In stdio methods, `fflush()` and `ferror()` are checked before `fclose()`, and the return value of `fclose()` is also verified. Before the target is opened, source and target are compared by (`st_dev`, `st_ino`): opening the target truncates it, so copying a file onto itself or onto one of its hard links would destroy the source and is refused.

### Experimental Setup and Controlled Conditions
* **Hardware & OS:** Intel Core i5-9300H @ 2.40 GHz (8 logical CPUs), `Linux 6.18.58.1-microsoft-standard-WSL2 x86_64`, `gcc 15.2.0` (`-std=c11 -D_XOPEN_SOURCE=700 -Wall -Wextra -Wpedantic -g`).
* **File System & Data:** 20 MiB (`20,971,520` bytes) random binary file generated from `/dev/urandom` inside a temporary directory on `tmpfs` (`/tmp`).
* **Independent Variables:** Copy method (A, B, C, D) and buffer size (1 B, 128 B, 1 KiB, 8 KiB, 64 KiB).
* **Recorded Outcome:** Real, user and system time of every run in seconds, and whether the copy is identical to the source.
* **Held Constant:** Machine, file system, source file, compiler flags (no optimisation, so the per-byte cost of Methods A and C is an upper bound), a warm page cache, and a target that is recreated by every run.
* **Measurement Method:** External timing via `/usr/bin/time -f "%e,%U,%S"` on standalone `./mycat_bench -m <M> [-b <B>] src dst`. Each variant executes 1 unrecorded warm-up run followed by 3 measured runs. Output correctness is verified after each run using `cmp -s src dst` (excluded from the timed interval).
* **Scope of Measurement:** Timings include reading from the source, writing to the kernel page cache, and flushing user-space stdio buffers (`fflush`/`fclose`); they do **not** include `fsync(2)` to physical disk.
* **Follow-up with a larger file (`make e4-large`):** 20 MiB is copied in about 10 ms with large buffers, which is the resolution of `/usr/bin/time`. Methods B and D were therefore repeated with 1, 8 and 64 KiB buffers and a 512 MiB file, 1 warm-up and 3 measured runs each, timed with the bash keyword `time` (1 ms resolution). This was run on another machine (virtual machine with 2 CPUs, Intel Xeon @ 2.10 GHz, Linux 6.18.44, `ext4`, `gcc 13.3.0`), so its times are compared only with each other and not with Table E4.1.

---

## 3. Experimental Results (E4)

All 30 measured runs (10 variants × 3 repetitions) passed byte-for-byte verification (`cmp -s`: 100% PASS).

### Table E4.1: Real Execution Time (s) Across 3 Runs and Mean (20 MiB File)

| Method / Buffer | Run 1 (s) | Run 2 (s) | Run 3 (s) | Mean Real (s) | Correct |
| :--- | ---: | ---: | ---: | ---: | :---: |
| A: `read/write` - 1 B | 39.25 | 36.89 | 36.64 | **37.593** | PASS |
| B: `read/write` - 128 B | 0.32 | 0.51 | 0.34 | **0.390** | PASS |
| B: `read/write` - 1 KiB | 0.06 | 0.05 | 0.04 | **0.050** | PASS |
| B: `read/write` - 8 KiB | 0.01 | 0.02 | 0.01 | **0.013** | PASS |
| B: `read/write` - 64 KiB | 0.01 | 0.01 | 0.01 | **0.010** | PASS |
| C: `fgetc/fputc` - 1 B | 0.12 | 0.11 | 0.12 | **0.117** | PASS |
| D: `fread/fwrite` - 128 B | 0.02 | 0.02 | 0.02 | **0.020** | PASS |
| D: `fread/fwrite` - 1 KiB | 0.02 | 0.01 | 0.02 | **0.017** | PASS |
| D: `fread/fwrite` - 8 KiB | 0.01 | 0.01 | 0.01 | **0.010** | PASS |
| D: `fread/fwrite` - 64 KiB | 0.01 | 0.01 | 0.01 | **0.010** | PASS |

### Table E4.2: Mean Real, User, and System Time Breakdown (s)

| Method / Buffer | Mean Real (s) | Mean User (s) | Mean Sys (s) | Approx. Syscalls (R+W) |
| :--- | ---: | ---: | ---: | ---: |
| A: `read/write` - 1 B | 37.593 | 15.233 | 22.350 | ~41,943,040 |
| B: `read/write` - 128 B | 0.390 | 0.130 | 0.253 | ~327,680 |
| B: `read/write` - 1 KiB | 0.050 | 0.013 | 0.027 | ~40,960 |
| B: `read/write` - 8 KiB | 0.013 | 0.000 | 0.010 | ~5,120 |
| B: `read/write` - 64 KiB | 0.010 | 0.000 | 0.007 | ~640 |
| C: `fgetc/fputc` - 1 B | 0.117 | 0.103 | 0.007 | ~10,240 (internal 4 KiB) |
| D: `fread/fwrite` - 128 B | 0.020 | 0.007 | 0.007 | ~10,240 (internal 4 KiB) |
| D: `fread/fwrite` - 1 KiB | 0.017 | 0.003 | 0.007 | ~10,240 (internal 4 KiB) |
| D: `fread/fwrite` - 8 KiB | 0.010 | 0.000 | 0.010 | ~7,680 |
| D: `fread/fwrite` - 64 KiB | 0.010 | 0.000 | 0.007 | ~960 |

The call counts of A and B follow from file size and buffer size; those of C and D were counted with `strace` (glibc 2.39) and may differ slightly in other versions of the library.

### Table E4.3: Follow-up with a 512 MiB File, Time in Seconds (all 18 copies PASS)

| Method / Buffer | Run 1 | Run 2 | Run 3 | Mean Real | Mean User | Mean Sys |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| B: `read/write` - 1 KiB | 1.250 | 1.137 | 1.510 | **1.299** | 0.074 | 0.956 |
| B: `read/write` - 8 KiB | 0.761 | 0.753 | 0.724 | **0.746** | 0.012 | 0.401 |
| B: `read/write` - 64 KiB | 0.658 | 0.622 | 0.643 | **0.641** | 0.001 | 0.298 |
| D: `fread/fwrite` - 1 KiB | 0.915 | 0.906 | 0.984 | **0.935** | 0.047 | 0.574 |
| D: `fread/fwrite` - 8 KiB | 0.840 | 0.794 | 0.813 | **0.816** | 0.013 | 0.503 |
| D: `fread/fwrite` - 64 KiB | 0.733 | 0.785 | 0.856 | **0.791** | 0.008 | 0.404 |

![Figure E4.1: Mean real time in s of one copy against the buffer size, (a) for the 20 MiB file and (b) for the 512 MiB file; bars show the fastest and the slowest of 3 runs](results/E4_chart.png)

---

## 4. Discussion and Hypothesis Evaluation

* **H1 (Supported):** Unbuffered byte-level system calls (Method A) averaged **37.593 s** (Table E4.1, Figure E4.1a), whereas buffered system calls (Method B) took **0.390 s** at 128 B (~96× faster) and **0.010 s** at 64 KiB (more than 3,000× faster; the exact factor is uncertain, because 0.010 s is the resolution of the timer). For a 20 MiB file, Method A executes roughly 41.9 million `read`/`write` system calls. Each call triggers a user-to-kernel mode switch, syscall dispatch, and VFS overhead, which directly explains why kernel time dominates Method A (`22.350 s` sys vs. `15.233 s` user, Table E4.2).
* **H2 (Supported):** Increasing the buffer size in Method B yields dramatic initial speedups—dropping from `37.593 s` (1 B) to `0.390 s` (128 B), `0.050 s` (1 KiB), and `0.013 s` (8 KiB)—because the number of system calls scales inversely with buffer size ($\text{syscalls} \approx 2 \times \frac{\text{file size}}{\text{buffer size}}$). Beyond 8 KiB, diminishing returns set in. In Table E4.1 the values for 8 KiB and 64 KiB (`0.013 s` and `0.010 s`) differ by less than the timer resolution, so they cannot show this reliably; the 512 MiB file can (Table E4.3, Figure E4.1b): 8 times larger buffers reduce the time from `1.299 s` to `0.746 s` (43 %) between 1 KiB and 8 KiB, but only from `0.746 s` to `0.641 s` (14 %) between 8 KiB and 64 KiB. The number of calls falls by the same factor in both steps, but the cost of copying the data itself stays and then dominates.
* **Why Method C and small-buffer Method D outperform Method A and small-buffer Method B:**  
  Although Method C copies one byte per loop iteration, it averages **0.117 s** (~321× faster than Method A) with only `0.007 s` of sys time (Table E4.2). The C standard library (`stdio`) maintains an internal user-space buffer (typically 4 KiB, aligned with `st_blksize`), batching thousands of `fgetc`/`fputc` calls into a single `read`/`write` syscall. Most of Method C's time (`0.103 s`) is spent in user-space function-call overhead. Similarly, Method D at 128 B achieves `0.020 s` versus Method B's `0.390 s` (~19.5× faster) because `stdio` buffers small `fread`/`fwrite` chunks in user space before issuing syscalls. With 8 KiB and 64 KiB buffers the advantage of `stdio` disappears: both methods reach the timer resolution in Table E4.1, and with the 512 MiB file Method D is slower than Method B (`0.816 s` against `0.746 s` at 8 KiB, `0.791 s` against `0.641 s` at 64 KiB), because it issues more system calls for the same data.
* **Run-to-Run Variance and Limitations:**  
  Minor variance (e.g., Method A ranging from `36.64 s` to `39.25 s`, Method B 128 B spiking to `0.51 s` on Run 2) stems from WSL2 virtualization overhead, OS scheduler preemption, and CPU frequency scaling. Additionally, `/usr/bin/time` has 10 ms (`0.01 s`) resolution and `/tmp` is backed by `tmpfs` (RAM), so the fast variants (8 KiB and 64 KiB) hit the measurement floor; this is why the 512 MiB follow-up was added. Its runs vary by up to 29 % (B, 1 KiB: `1.137 s` to `1.510 s`), which is expected on a shared virtual machine whose page cache is written back to disk in the background. All sources were read from a warm cache, so the results do not describe reading from a cold disk.
