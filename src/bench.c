/*
 * bench.c - Student 3: four-method copy benchmark (read/write vs stdio).
 *
 * Linked into both minishell (built-in) and the standalone mycat_bench program.
 * The program does not measure time itself: tests/bench.sh times it from outside.
 */
#include "bench.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define VERIFY_BUF_SIZE 65536

/* Write all 'len' bytes to fd, completing short writes in a loop. */
static int write_all(int fd, const unsigned char *buf, size_t len, const char *path) {
    size_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, buf + written, len - written);
        if (n < 0) {
            fprintf(stderr, "mycat_bench: write '%s': %s\n", path, strerror(errno));
            return -1;
        }
        if (n == 0) {
            fprintf(stderr, "mycat_bench: write '%s': wrote 0 bytes\n", path);
            return -1;
        }
        written += (size_t)n;
    }
    return 0;
}

/* Method A: Unbuffered byte-level system calls (1 byte per read/write). */
static int copy_method_a(const char *src, const char *dst) {
    int in_fd = -1;
    int out_fd = -1;
    unsigned char c;
    ssize_t n;
    int rc = 1;

    in_fd = open(src, O_RDONLY);
    if (in_fd < 0) {
        fprintf(stderr, "mycat_bench: open '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd < 0) {
        fprintf(stderr, "mycat_bench: open '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    while ((n = read(in_fd, &c, 1)) > 0) {
        if (write_all(out_fd, &c, 1, dst) != 0) {
            goto cleanup;
        }
    }
    if (n < 0) {
        fprintf(stderr, "mycat_bench: read '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    rc = 0;

cleanup:
    if (in_fd >= 0 && close(in_fd) != 0) {
        fprintf(stderr, "mycat_bench: close '%s': %s\n", src, strerror(errno));
        rc = 1;
    }
    if (out_fd >= 0 && close(out_fd) != 0) {
        fprintf(stderr, "mycat_bench: close '%s': %s\n", dst, strerror(errno));
        rc = 1;
    }
    return rc;
}

/* Method B: Buffered system calls with caller-specified buffer size. */
static int copy_method_b(const char *src, const char *dst, size_t buf_size) {
    int in_fd = -1;
    int out_fd = -1;
    unsigned char *buf = NULL;
    ssize_t n;
    int rc = 1;

    buf = malloc(buf_size);
    if (buf == NULL) {
        fprintf(stderr, "mycat_bench: malloc %zu: %s\n", buf_size, strerror(errno));
        goto cleanup;
    }

    in_fd = open(src, O_RDONLY);
    if (in_fd < 0) {
        fprintf(stderr, "mycat_bench: open '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd < 0) {
        fprintf(stderr, "mycat_bench: open '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    while ((n = read(in_fd, buf, buf_size)) > 0) {
        if (write_all(out_fd, buf, (size_t)n, dst) != 0) {
            goto cleanup;
        }
    }
    if (n < 0) {
        fprintf(stderr, "mycat_bench: read '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    rc = 0;

cleanup:
    free(buf);
    if (in_fd >= 0 && close(in_fd) != 0) {
        fprintf(stderr, "mycat_bench: close '%s': %s\n", src, strerror(errno));
        rc = 1;
    }
    if (out_fd >= 0 && close(out_fd) != 0) {
        fprintf(stderr, "mycat_bench: close '%s': %s\n", dst, strerror(errno));
        rc = 1;
    }
    return rc;
}

/* Method C: Character-level standard C I/O (fgetc/fputc). */
static int copy_method_c(const char *src, const char *dst) {
    FILE *in = NULL;
    FILE *out = NULL;
    int c;
    int rc = 1;

    in = fopen(src, "rb");
    if (in == NULL) {
        fprintf(stderr, "mycat_bench: fopen '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    out = fopen(dst, "wb");
    if (out == NULL) {
        fprintf(stderr, "mycat_bench: fopen '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    while ((c = fgetc(in)) != EOF) {
        if (fputc(c, out) == EOF) {
            fprintf(stderr, "mycat_bench: fputc '%s': %s\n", dst, strerror(errno));
            goto cleanup;
        }
    }

    if (ferror(in)) {
        fprintf(stderr, "mycat_bench: fgetc '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    if (fflush(out) != 0 || ferror(out)) {
        fprintf(stderr, "mycat_bench: fflush '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    rc = 0;

cleanup:
    if (in != NULL && fclose(in) != 0) {
        fprintf(stderr, "mycat_bench: fclose '%s': %s\n", src, strerror(errno));
        rc = 1;
    }
    if (out != NULL && fclose(out) != 0) {
        fprintf(stderr, "mycat_bench: fclose '%s': %s\n", dst, strerror(errno));
        rc = 1;
    }
    return rc;
}

/* Method D: Buffered standard C I/O (fread/fwrite) with given buffer size. */
static int copy_method_d(const char *src, const char *dst, size_t buf_size) {
    FILE *in = NULL;
    FILE *out = NULL;
    unsigned char *buf = NULL;
    size_t n;
    int rc = 1;

    buf = malloc(buf_size);
    if (buf == NULL) {
        fprintf(stderr, "mycat_bench: malloc %zu: %s\n", buf_size, strerror(errno));
        goto cleanup;
    }

    in = fopen(src, "rb");
    if (in == NULL) {
        fprintf(stderr, "mycat_bench: fopen '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    out = fopen(dst, "wb");
    if (out == NULL) {
        fprintf(stderr, "mycat_bench: fopen '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    while ((n = fread(buf, 1, buf_size, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fprintf(stderr, "mycat_bench: fwrite '%s': %s\n", dst, strerror(errno));
            goto cleanup;
        }
    }

    if (ferror(in)) {
        fprintf(stderr, "mycat_bench: fread '%s': %s\n", src, strerror(errno));
        goto cleanup;
    }

    if (fflush(out) != 0 || ferror(out)) {
        fprintf(stderr, "mycat_bench: fflush '%s': %s\n", dst, strerror(errno));
        goto cleanup;
    }

    rc = 0;

cleanup:
    free(buf);
    if (in != NULL && fclose(in) != 0) {
        fprintf(stderr, "mycat_bench: fclose '%s': %s\n", src, strerror(errno));
        rc = 1;
    }
    if (out != NULL && fclose(out) != 0) {
        fprintf(stderr, "mycat_bench: fclose '%s': %s\n", dst, strerror(errno));
        rc = 1;
    }
    return rc;
}

/* Verify that src and dst have identical size and byte-for-byte content. */
static int verify_copy(const char *src, const char *dst, off_t *dst_size_out) {
    struct stat st_src;
    struct stat st_dst;
    FILE *f1 = NULL;
    FILE *f2 = NULL;
    unsigned char *b1 = NULL;
    unsigned char *b2 = NULL;
    int match = 0;

    if (stat(src, &st_src) != 0) {
        fprintf(stderr, "mycat_bench: stat '%s': %s\n", src, strerror(errno));
        return 0;
    }
    if (stat(dst, &st_dst) != 0) {
        fprintf(stderr, "mycat_bench: stat '%s': %s\n", dst, strerror(errno));
        return 0;
    }
    if (dst_size_out != NULL) {
        *dst_size_out = st_dst.st_size;
    }
    if (st_src.st_size != st_dst.st_size) {
        return 0;
    }

    b1 = malloc(VERIFY_BUF_SIZE);
    b2 = malloc(VERIFY_BUF_SIZE);
    if (b1 == NULL || b2 == NULL) {
        fprintf(stderr, "mycat_bench: malloc: %s\n", strerror(errno));
        goto cleanup;
    }

    f1 = fopen(src, "rb");
    f2 = (f1 != NULL) ? fopen(dst, "rb") : NULL;
    if (f1 == NULL || f2 == NULL) {
        fprintf(stderr, "mycat_bench: fopen '%s': %s\n", f1 == NULL ? src : dst, strerror(errno));
        goto cleanup;
    }

    for (;;) {
        size_t n1 = fread(b1, 1, VERIFY_BUF_SIZE, f1);
        size_t n2 = fread(b2, 1, VERIFY_BUF_SIZE, f2);
        if (n1 != n2) {
            goto cleanup;
        }
        if (n1 == 0) {
            break;
        }
        if (memcmp(b1, b2, n1) != 0) {
            goto cleanup;
        }
    }

    if (!ferror(f1) && !ferror(f2)) {
        match = 1;
    }

cleanup:
    free(b1);
    free(b2);
    if (f1 != NULL) {
        fclose(f1);
    }
    if (f2 != NULL) {
        fclose(f2);
    }
    return match;
}

/* Checks the arguments before any target is opened. Opening the target truncates it, so
 * copying a file onto itself (same name, hard link or symbolic link) would destroy the
 * source. Two names refer to the same file if (st_dev, st_ino) are equal.
 * Returns 0 if the copy may start, 1 otherwise (error printed). */
static int check_paths(const char *src, const char *dst) {
    struct stat st_src;
    struct stat st_dst;

    if (stat(src, &st_src) != 0) {
        fprintf(stderr, "mycat_bench: stat '%s': %s\n", src, strerror(errno));
        return 1;
    }
    if (!S_ISREG(st_src.st_mode)) {
        fprintf(stderr, "mycat_bench: '%s': not a regular file\n", src);
        return 1;
    }
    /* A target that does not exist yet is the normal case. */
    if (stat(dst, &st_dst) == 0 &&
        st_src.st_dev == st_dst.st_dev && st_src.st_ino == st_dst.st_ino) {
        fprintf(stderr, "mycat_bench: '%s' and '%s' are the same file\n", src, dst);
        return 1;
    }
    return 0;
}

static int run_variant(char method, size_t buf_size, const char *src, const char *dst) {
    switch (method) {
        case 'A':
            return copy_method_a(src, dst);
        case 'B':
            return copy_method_b(src, dst, buf_size);
        case 'C':
            return copy_method_c(src, dst);
        case 'D':
            return copy_method_d(src, dst, buf_size);
        default:
            fprintf(stderr, "mycat_bench: unknown method '%c'\n", method);
            return 2;
    }
}

static int parse_buf_size(const char *str, size_t *out) {
    char *end = NULL;
    unsigned long long val;

    if (str == NULL || str[0] == '\0' || str[0] == '-') {
        return -1;
    }
    errno = 0;
    val = strtoull(str, &end, 10);
    if (errno != 0 || *end != '\0' || val == 0) {
        return -1;
    }
    *out = (size_t)val;
    return 0;
}

static void print_usage(void) {
    fprintf(stderr,
            "usage: mycat_bench source target\n"
            "       mycat_bench -m A|B|C|D [-b BYTES] source target\n");
}

static int run_all_variants(const char *src, const char *dst_prefix) {
    struct variant {
        const char *label;
        const char *suffix;
        char method;
        size_t buf_size;
    };

    static const struct variant variants[] = {
        {"A (1 B syscall)",    "A",      'A', 1},
        {"B (128 B syscall)",  "B128",   'B', 128},
        {"B (1 KiB syscall)",  "B1024",  'B', 1024},
        {"B (8 KiB syscall)",  "B8192",  'B', 8192},
        {"B (64 KiB syscall)", "B65536", 'B', 65536},
        {"C (fgetc/fputc)",    "C",      'C', 1},
        {"D (128 B stdio)",    "D128",   'D', 128},
        {"D (1 KiB stdio)",    "D1024",  'D', 1024},
        {"D (8 KiB stdio)",    "D8192",  'D', 8192},
        {"D (64 KiB stdio)",   "D65536", 'D', 65536}
    };

    size_t count = sizeof(variants) / sizeof(variants[0]);
    int all_ok = 1;
    struct stat st;

    /* Report an unusable source once instead of once per variant. */
    if (stat(src, &st) != 0) {
        fprintf(stderr, "mycat_bench: stat '%s': %s\n", src, strerror(errno));
        return 1;
    }

    printf("%-20s %-12s %s\n", "Variant", "Size (B)", "Status");
    printf("%-20s %-12s %s\n", "--------------------", "------------", "------");

    for (size_t i = 0; i < count; i++) {
        size_t path_len = strlen(dst_prefix) + 1 + strlen(variants[i].suffix) + 1;
        char *out_path = malloc(path_len);
        if (out_path == NULL) {
            fprintf(stderr, "mycat_bench: malloc: %s\n", strerror(errno));
            return 1;
        }
        snprintf(out_path, path_len, "%s.%s", dst_prefix, variants[i].suffix);

        int rc = check_paths(src, out_path);
        if (rc == 0) {
            rc = run_variant(variants[i].method, variants[i].buf_size, src, out_path);
        }
        off_t sz = 0;
        int ok = (rc == 0) && verify_copy(src, out_path, &sz);

        printf("%-20s %-12lld %s\n",
               variants[i].label,
               (long long)sz,
               ok ? "PASS" : "FAIL");

        if (!ok) {
            all_ok = 0;
        }
        free(out_path);
    }

    return all_ok ? 0 : 1;
}

int builtin_mycat_bench(int argc, char **argv) {
    if (argc == 3 && argv[1][0] != '-') {
        return run_all_variants(argv[1], argv[2]);
    }

    char method = '\0';
    size_t buf_size = 0;
    int has_buf = 0;
    int i = 1;

    while (i < argc && argv[i][0] == '-') {
        if (strcmp(argv[i], "-m") == 0) {
            if (i + 1 >= argc || strlen(argv[i + 1]) != 1) {
                print_usage();
                return 2;
            }
            method = argv[i + 1][0];
            i += 2;
        } else if (strcmp(argv[i], "-b") == 0) {
            if (i + 1 >= argc || parse_buf_size(argv[i + 1], &buf_size) != 0) {
                fprintf(stderr, "mycat_bench: invalid buffer size\n");
                return 2;
            }
            has_buf = 1;
            i += 2;
        } else {
            print_usage();
            return 2;
        }
    }

    if (method == '\0' || argc - i != 2) {
        print_usage();
        return 2;
    }

    if ((method == 'B' || method == 'D') && !has_buf) {
        fprintf(stderr, "mycat_bench: method %c requires -b BYTES\n", method);
        return 2;
    }

    if (method != 'A' && method != 'B' && method != 'C' && method != 'D') {
        fprintf(stderr, "mycat_bench: method must be A, B, C, or D\n");
        return 2;
    }

    if (check_paths(argv[i], argv[i + 1]) != 0) {
        return 1;
    }
    return run_variant(method, buf_size, argv[i], argv[i + 1]);
}
