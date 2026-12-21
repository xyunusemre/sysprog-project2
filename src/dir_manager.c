/*
 * dir_manager.c - Student 2: directory listing (myls) and recursive size
 *                 analysis with inode tracking (mydu).
 *
 * myls [-F] [dir]
 *   Reads all names first, closes the directory, sorts and prints them.
 *
 * mydu [-n] [dir]
 *   Adds up st_size of the regular files below dir. The tree is walked with a
 *   stack of paths instead of recursion, so only one DIR* is open at any time.
 *   Files and directories are remembered by their (st_dev, st_ino) pair.
 */
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "dir_manager.h"

/* ======================================================================
 * Shared helpers
 * ==================================================================== */

/* Prints "cmd: path: reason" for the current errno. */
static void report_error(const char *cmd, const char *path)
{
    int err = errno;

    fflush(stdout);   /* keep normal output and error messages in order */
    fprintf(stderr, "%s: %s: %s\n", cmd, path, strerror(err));
}

static int is_dot_or_dotdot(const char *name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

/* Returns a newly allocated "dir/name", or NULL if memory runs out.
 * The buffer is sized from the two strings, so the path cannot overflow. */
static char *join_path(const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    const char *sep = (dlen > 0 && dir[dlen - 1] == '/') ? "" : "/";
    size_t size = dlen + strlen(sep) + strlen(name) + 1;
    char *path = malloc(size);

    if (path != NULL)
        snprintf(path, size, "%s%s%s", dir, sep, name);
    return path;
}

/* Growing array of strings. It owns the strings it stores.
 * myls uses it as a list of names, mydu as a stack of directory paths. */
typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} str_list_t;

/* Takes ownership of s (s may be NULL after a failed allocation).
 * Returns 0, or -1 if memory runs out; s is freed in that case. */
static int list_push(str_list_t *list, char *s)
{
    if (s == NULL)
        return -1;
    if (list->count == list->capacity) {
        size_t capacity = (list->capacity == 0) ? 16 : list->capacity * 2;
        /* Keep the old pointer until realloc() is known to have succeeded. */
        char **items = realloc(list->items, capacity * sizeof *items);
        if (items == NULL) {
            free(s);
            return -1;
        }
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = s;
    return 0;
}

static void list_free(str_list_t *list)
{
    for (size_t i = 0; i < list->count; i++)
        free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = list->capacity = 0;
}

/* ======================================================================
 * myls
 * ==================================================================== */

/* qsort() passes pointers to the elements, i.e. pointers to char pointers. */
static int compare_names(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Suffix for myls -F. st must come from lstat(): stat() would describe the
 * target of a symbolic link, so a link could never be recognised. */
static const char *type_suffix(const struct stat *st)
{
    if (S_ISDIR(st->st_mode))
        return "/";
    if (S_ISLNK(st->st_mode))
        return "@";
    if (S_ISREG(st->st_mode) && (st->st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
        return "*";
    return "";
}

/* Copies the visible names of dir into names. Returns 0 or 1 (error printed). */
static int read_names(const char *dir, str_list_t *names)
{
    DIR *dp = opendir(dir);
    if (dp == NULL) {
        report_error("myls", dir);
        return 1;
    }

    int status = 0;
    for (;;) {
        /* readdir() returns NULL both at the end and on error;
         * only errno tells the two cases apart. */
        errno = 0;
        struct dirent *entry = readdir(dp);
        if (entry == NULL) {
            if (errno != 0) {
                report_error("myls", dir);
                status = 1;
            }
            break;
        }
        if (entry->d_name[0] == '.')      /* hidden files, "." and ".." */
            continue;
        /* The next readdir() may overwrite d_name, so the name is copied. */
        if (list_push(names, strdup(entry->d_name)) < 0) {
            fprintf(stderr, "myls: %s: out of memory\n", dir);
            status = 1;
            break;
        }
    }

    if (closedir(dp) < 0) {
        report_error("myls", dir);
        status = 1;
    }
    return status;
}

int builtin_myls(int argc, char **argv)
{
    int show_type = 0;
    const char *dir = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-F") == 0) {
            show_type = 1;
        } else if (argv[i][0] == '-' || dir != NULL) {
            fprintf(stderr, "usage: myls [-F] [dir]\n");
            return 2;
        } else {
            dir = argv[i];
        }
    }
    if (dir == NULL)
        dir = ".";

    str_list_t names = { 0 };
    int status = read_names(dir, &names);

    if (names.count > 1)
        qsort(names.items, names.count, sizeof *names.items, compare_names);

    for (size_t i = 0; i < names.count; i++) {
        const char *suffix = "";

        if (show_type) {
            struct stat st;
            char *path = join_path(dir, names.items[i]);

            if (path == NULL) {
                fprintf(stderr, "myls: %s: out of memory\n", names.items[i]);
                status = 1;
            } else if (lstat(path, &st) < 0) {
                report_error("myls", path);   /* still listed, without a suffix */
                status = 1;
            } else {
                suffix = type_suffix(&st);
            }
            free(path);
        }
        printf("%s%s\n", names.items[i], suffix);
    }

    list_free(&names);
    return status;
}

/* ======================================================================
 * Set of visited inodes
 *
 * An inode number is unique only within one file system, so the key is the
 * pair (st_dev, st_ino). Hash table with open addressing: a pair is stored in
 * the first free slot at or after its hash position. A lookup takes constant
 * time on average; a plain array would need a full scan for every file.
 * ==================================================================== */

typedef struct {
    dev_t dev;
    ino_t ino;
    int used;
} inode_slot_t;

typedef struct {
    inode_slot_t *slots;
    size_t count;
    size_t capacity;     /* 0 or a power of two */
} inode_set_t;

/* Returns the slot that holds the pair, or the free slot where it belongs.
 * There is always a free slot, because the table is never more than half full. */
static inode_slot_t *find_slot(inode_slot_t *slots, size_t capacity, dev_t dev, ino_t ino)
{
    /* Multiplying by a large odd constant spreads consecutive inode numbers. */
    uint64_t hash = ((uint64_t)ino ^ ((uint64_t)dev << 32)) * UINT64_C(0x9E3779B97F4A7C15);
    size_t i = (size_t)(hash >> 32) & (capacity - 1);

    while (slots[i].used && (slots[i].dev != dev || slots[i].ino != ino))
        i = (i + 1) & (capacity - 1);
    return &slots[i];
}

/* Doubles the table and puts every pair into its new position. */
static int set_grow(inode_set_t *set)
{
    size_t capacity = (set->capacity == 0) ? 64 : set->capacity * 2;
    inode_slot_t *slots = calloc(capacity, sizeof *slots);

    if (slots == NULL)
        return -1;
    for (size_t i = 0; i < set->capacity; i++)
        if (set->slots[i].used)
            *find_slot(slots, capacity, set->slots[i].dev, set->slots[i].ino) = set->slots[i];
    free(set->slots);
    set->slots = slots;
    set->capacity = capacity;
    return 0;
}

/* Returns 1 if the inode was added, 0 if it was already there, -1 if memory runs out. */
static int set_add(inode_set_t *set, const struct stat *st)
{
    if (set->count * 2 >= set->capacity && set_grow(set) < 0)
        return -1;

    inode_slot_t *slot = find_slot(set->slots, set->capacity, st->st_dev, st->st_ino);
    if (slot->used)
        return 0;
    slot->dev = st->st_dev;
    slot->ino = st->st_ino;
    slot->used = 1;
    set->count++;
    return 1;
}

static void set_free(inode_set_t *set)
{
    free(set->slots);
    set->slots = NULL;
    set->count = set->capacity = 0;
}

/* ======================================================================
 * mydu
 * ==================================================================== */

typedef struct {
    int track_links;               /* 0 with -n */
    str_list_t pending;            /* directories that still have to be read */
    inode_set_t seen_files;
    inode_set_t seen_dirs;
    unsigned long long bytes;      /* sum of st_size */
    unsigned long long files;      /* directory entries that are regular files */
    unsigned long long repeated;   /* of these: skipped, inode already counted */
    unsigned long long dirs;       /* directories opened successfully */
    unsigned long long errors;
} walk_t;

/* Handles one entry of a directory. Takes ownership of path.
 * Returns 0, or -1 if memory runs out (the walk cannot continue). */
static int visit_entry(walk_t *w, char *path)
{
    struct stat st;
    int added;

    /* lstat() describes a symbolic link itself, so links are never followed. */
    if (lstat(path, &st) < 0) {
        report_error("mydu", path);
        w->errors++;
        free(path);
        return 0;
    }

    if (S_ISDIR(st.st_mode)) {
        added = set_add(&w->seen_dirs, &st);
        if (added == 1)
            return list_push(&w->pending, path);   /* read later; path now belongs to the list */
        free(path);
        return (added < 0) ? -1 : 0;
    }

    free(path);
    if (!S_ISREG(st.st_mode))      /* links, pipes, sockets and devices are not counted */
        return 0;

    w->files++;
    if (w->track_links) {
        added = set_add(&w->seen_files, &st);
        if (added < 0)
            return -1;
        if (added == 0) {          /* another name of a file that is already counted */
            w->repeated++;
            return 0;
        }
    }
    w->bytes += (unsigned long long)st.st_size;
    return 0;
}

/* Reads one directory completely and closes it before the next one is opened.
 * Returns 0, or -1 if memory runs out. */
static int scan_directory(walk_t *w, const char *dir)
{
    DIR *dp = opendir(dir);
    if (dp == NULL) {
        report_error("mydu", dir);
        w->errors++;
        return 0;                  /* the rest of the tree is still visited */
    }
    w->dirs++;

    int result = 0;
    while (result == 0) {
        errno = 0;
        struct dirent *entry = readdir(dp);
        if (entry == NULL) {
            if (errno != 0) {
                report_error("mydu", dir);
                w->errors++;
            }
            break;
        }
        if (is_dot_or_dotdot(entry->d_name))
            continue;
        char *path = join_path(dir, entry->d_name);
        result = (path == NULL) ? -1 : visit_entry(w, path);
    }

    if (closedir(dp) < 0) {
        report_error("mydu", dir);
        w->errors++;
    }
    return result;
}

static void print_total(const walk_t *w)
{
    static const char *const UNITS[] = { "KiB", "MiB", "GiB", "TiB" };
    double value = (double)w->bytes / 1024.0;
    size_t unit = 0;

    while (value >= 1024.0 && unit + 1 < sizeof UNITS / sizeof UNITS[0]) {
        value /= 1024.0;
        unit++;
    }
    printf("total: %llu bytes (%.2f %s)\n", w->bytes, value, UNITS[unit]);
    printf("files: %llu, directories: %llu, repeated hard links skipped: %llu, errors: %llu\n",
           w->files, w->dirs, w->repeated, w->errors);
}

int builtin_mydu(int argc, char **argv)
{
    walk_t w = { .track_links = 1 };
    const char *start = NULL;
    struct stat st;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            w.track_links = 0;
        } else if (argv[i][0] == '-' || start != NULL) {
            fprintf(stderr, "usage: mydu [-n] [dir]\n");
            return 2;
        } else {
            start = argv[i];
        }
    }
    if (start == NULL)
        start = ".";

    /* stat() here, lstat() everywhere below: a link that the user names as the
     * starting point is followed, a link found inside the tree is not. */
    if (stat(start, &st) < 0) {
        report_error("mydu", start);
        return 1;
    }
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        report_error("mydu", start);
        return 1;
    }

    int result = (set_add(&w.seen_dirs, &st) < 0) ? -1 : list_push(&w.pending, strdup(start));
    while (result == 0 && w.pending.count > 0) {
        char *dir = w.pending.items[--w.pending.count];   /* pop: ownership moves here */
        result = scan_directory(&w, dir);
        free(dir);
    }

    int status = (w.errors > 0) ? 1 : 0;
    if (result < 0) {
        fprintf(stderr, "mydu: %s: out of memory, no total computed\n", start);
        status = 1;
    } else {
        print_total(&w);
    }

    list_free(&w.pending);
    set_free(&w.seen_files);
    set_free(&w.seen_dirs);
    return status;
}
