/*
 * file_ops.c - Student 3: mylink, mysymlink, myreadlink, mychmod, myumask, myunlink
 *              and unlink_demo. Every command checks its arguments (usage: status 2)
 *              and reports a failed system call with the path (status 1).
 */
#include "file_ops.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Parse a strict octal mode string (e.g., "640", "0755") in [0, max_mode]. */
static int parse_octal_mode(const char *str, mode_t max_mode, mode_t *out) {
    char *end = NULL;
    long val;

    if (str == NULL || str[0] == '\0') {
        return -1;
    }
    if (str[0] < '0' || str[0] > '7') {
        return -1;
    }

    errno = 0;
    val = strtol(str, &end, 8);
    if (errno != 0 || *end != '\0' || val < 0 || (unsigned long)val > (unsigned long)max_mode) {
        return -1;
    }

    *out = (mode_t)val;
    return 0;
}

int builtin_mylink(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: mylink source target\n");
        return 2;
    }

    if (link(argv[1], argv[2]) != 0) {
        fprintf(stderr, "mylink: link '%s' -> '%s': %s\n", argv[1], argv[2], strerror(errno));
        return 1;
    }

    return 0;
}

int builtin_mysymlink(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: mysymlink target link_name\n");
        return 2;
    }

    if (symlink(argv[1], argv[2]) != 0) {
        fprintf(stderr, "mysymlink: symlink '%s' -> '%s': %s\n", argv[2], argv[1], strerror(errno));
        return 1;
    }

    return 0;
}

int builtin_myreadlink(int argc, char **argv) {
    size_t cap = 256;
    char *buf = NULL;

    if (argc != 2) {
        fprintf(stderr, "usage: myreadlink link_name\n");
        return 2;
    }

    for (;;) {
        char *tmp = realloc(buf, cap);
        if (tmp == NULL) {
            free(buf);
            fprintf(stderr, "myreadlink: realloc '%s': %s\n", argv[1], strerror(errno));
            return 1;
        }
        buf = tmp;

        ssize_t len = readlink(argv[1], buf, cap);
        if (len < 0) {
            fprintf(stderr, "myreadlink: readlink '%s': %s\n", argv[1], strerror(errno));
            free(buf);
            return 1;
        }

        /* readlink() does not NUL-terminate; len == cap means possible truncation. */
        if ((size_t)len < cap) {
            buf[len] = '\0';
            printf("%s\n", buf);
            free(buf);
            return 0;
        }

        if (cap > (size_t)SSIZE_MAX / 2) {
            fprintf(stderr, "myreadlink: readlink '%s': target path too long\n", argv[1]);
            free(buf);
            return 1;
        }
        cap *= 2;
    }
}

int builtin_mychmod(int argc, char **argv) {
    mode_t mode;

    if (argc != 3) {
        fprintf(stderr, "usage: mychmod mode file\n");
        return 2;
    }

    if (parse_octal_mode(argv[1], 07777, &mode) != 0) {
        fprintf(stderr, "mychmod: invalid octal mode '%s'\n", argv[1]);
        return 2;
    }

    if (chmod(argv[2], mode) != 0) {
        fprintf(stderr, "mychmod: chmod '%s': %s\n", argv[2], strerror(errno));
        return 1;
    }

    return 0;
}

/* Shows what the mask does: the kernel clears the masked bits of the requested mode
 * (mode & ~mask). Programs usually request 0666 for files and 0777 for directories. */
static void print_mask_effect(mode_t mask) {
    printf("effect: new files 0666 -> %04o, new directories 0777 -> %04o\n",
           (unsigned int)(0666 & ~mask), (unsigned int)(0777 & ~mask));
}

int builtin_myumask(int argc, char **argv) {
    if (argc == 1) {
        /* POSIX umask() both sets and returns the mask; read then restore it. */
        mode_t current = umask(0);
        umask(current);
        printf("umask: %04o\n", (unsigned int)current);
        print_mask_effect(current);
        return 0;
    }

    if (argc == 2) {
        mode_t new_mask;
        if (parse_octal_mode(argv[1], 0777, &new_mask) != 0) {
            fprintf(stderr, "myumask: invalid octal mask '%s'\n", argv[1]);
            return 2;
        }

        mode_t old_mask = umask(new_mask);
        printf("old umask: %04o, new umask: %04o\n",
               (unsigned int)old_mask, (unsigned int)new_mask);
        print_mask_effect(new_mask);
        return 0;
    }

    fprintf(stderr, "usage: myumask [mask]\n");
    return 2;
}

int builtin_myunlink(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: myunlink file\n");
        return 2;
    }

    if (unlink(argv[1]) != 0) {
        fprintf(stderr, "myunlink: unlink '%s': %s\n", argv[1], strerror(errno));
        return 1;
    }

    return 0;
}

/* Shows step by step that unlink() removes a name and not the file: the data stays
 * readable through the open descriptor until the last close(). */
int builtin_unlink_demo(int argc, char **argv) {
    const char *path;
    int fd;
    struct stat st;
    char proc_path[64];
    char proc_target[512];
    ssize_t plen;
    char buf[256];
    ssize_t nread;
    nlink_t nlink;

    if (argc != 2) {
        fprintf(stderr, "usage: unlink_demo file\n");
        return 2;
    }

    path = argv[1];
    fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "unlink_demo: open '%s': %s\n", path, strerror(errno));
        return 1;
    }

    if (fstat(fd, &st) != 0) {
        fprintf(stderr, "unlink_demo: fstat '%s': %s\n", path, strerror(errno));
        close(fd);
        return 1;
    }
    printf("1. Opened '%s' (fd=%d, ino=%lu, st_nlink=%lu)\n",
           path, fd, (unsigned long)st.st_ino, (unsigned long)st.st_nlink);

    if (unlink(path) != 0) {
        fprintf(stderr, "unlink_demo: unlink '%s': %s\n", path, strerror(errno));
        close(fd);
        return 1;
    }
    printf("2. Called unlink('%s')\n", path);

    if (access(path, F_OK) != 0) {
        printf("3. Directory entry check: access('%s') failed (%s) -> name removed from directory\n",
               path, strerror(errno));
    } else {
        printf("3. Directory entry check: '%s' still exists in directory\n", path);
    }

    if (fstat(fd, &st) != 0) {
        fprintf(stderr, "unlink_demo: fstat after unlink '%s': %s\n", path, strerror(errno));
        close(fd);
        return 1;
    }
    nlink = st.st_nlink;
    printf("4. Open fd metadata: ino=%lu, st_nlink=%lu (inode still alive while fd is open)\n",
           (unsigned long)st.st_ino, (unsigned long)nlink);

    snprintf(proc_path, sizeof(proc_path), "/proc/self/fd/%d", fd);
    plen = readlink(proc_path, proc_target, sizeof(proc_target) - 1);
    if (plen >= 0) {
        proc_target[plen] = '\0';
        printf("5. %s -> %s\n", proc_path, proc_target);
    }

    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
        fprintf(stderr, "unlink_demo: lseek '%s': %s\n", path, strerror(errno));
        close(fd);
        return 1;
    }

    printf("6. Reading data through open fd %d: ", fd);
    fflush(stdout);
    while ((nread = read(fd, buf, sizeof(buf))) > 0) {
        if (fwrite(buf, 1, (size_t)nread, stdout) != (size_t)nread) {
            fprintf(stderr, "unlink_demo: write stdout: %s\n", strerror(errno));
            close(fd);
            return 1;
        }
    }
    if (nread < 0) {
        fprintf(stderr, "unlink_demo: read '%s': %s\n", path, strerror(errno));
        close(fd);
        return 1;
    }
    printf("\n");

    if (close(fd) != 0) {
        fprintf(stderr, "unlink_demo: close '%s': %s\n", path, strerror(errno));
        return 1;
    }
    /* The inode is released only if neither a name nor an open descriptor is left. */
    if (nlink == 0) {
        printf("7. Closed fd %d -> inode and data blocks can now be reclaimed\n", fd);
    } else {
        printf("7. Closed fd %d -> inode stays: %lu other hard link(s) still name it\n",
               fd, (unsigned long)nlink);
    }

    return 0;
}
