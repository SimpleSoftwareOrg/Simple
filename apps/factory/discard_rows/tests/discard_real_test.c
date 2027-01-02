#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/discard_rows/discard_rows.h"
#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { ROOT_BYTES = 256, PATH_BYTES = 320, TEXT_BYTES = 384, WAIT_ROUNDS = 100, WAIT_MS = 20, START_ROUNDS = 1000, DRAIN_BYTES = 1024 };

extern char *mkdtemp(char *template_name);
extern int symlink(const char *target, const char *path);

static const char remove_path[] = "/usr/bin/rm";
static const char *const made_dirs[] = {"/runs", "/runs/7", "/runs/7/deep", "/runs/77", "/outside"};
static const char *const made_files[] = {"/runs/7/file", "/runs/7/deep/file", "/runs/77/file", "/outside/file"};
static const char *const kept[] = {"/runs/77/file", "/outside/file", "/runs/77", "/outside", "/runs"};
static char root[ROOT_BYTES];
static discard_rows rows;
static char last_word[TEXT_BYTES];
static char drained[DRAIN_BYTES];

static const char *under(const char *name) {
    static char path[PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s%s", root, name);
    return path;
}

static bool there(const char *name) {
    struct stat info;
    return stat(under(name), &info) == 0;
}

static bool make_file(const char *name) {
    FILE *file = fopen(under(name), "w");
    return file != NULL && fclose(file) == 0;
}

static bool make_tree(void) {
    const char *base = getenv("TMPDIR");
    char target[PATH_BYTES];
    (void)snprintf(root, sizeof root, "%s/discard-real-XXXXXX", base != NULL ? base : "/tmp");
    if (mkdtemp(root) == NULL) return false;
    for (size_t index = 0; index < sizeof made_dirs / sizeof made_dirs[0]; index++) {
        if (mkdir(under(made_dirs[index]), 0755) != 0) return false;
    }
    for (size_t index = 0; index < sizeof made_files / sizeof made_files[0]; index++) {
        if (!make_file(made_files[index])) return false;
    }
    (void)snprintf(target, sizeof target, "%s/outside", root);
    return symlink(target, under("/runs/7/link")) == 0;
}

static void remove_tree(void) {
    for (size_t index = 0; index < sizeof kept / sizeof kept[0]; index++) (void)remove(under(kept[index]));
    (void)rmdir(root);
}

static bool ends(pproc_t *proc, pproc_exit_t *info) {
    pproc_buffer_t buffer = {drained, sizeof drained};
    for (int round = 0; round < WAIT_ROUNDS; round++) {
        size_t count = 0;
        pproc_rc_t result;
        (void)pproc_read(proc, PPROC_STDOUT, buffer, &count);
        (void)pproc_read(proc, PPROC_STDERR, buffer, &count);
        result = pproc_poll_exit(proc, info);
        if (result != PPROC_AGAIN) return result == PPROC_OK;
        (void)poll(NULL, 0, WAIT_MS);
    }
    return false;
}

static bool starts(pproc_t *proc, const pproc_start_t *spec) {
    if (pproc_start(proc, spec) != PPROC_OK) return false;
    for (int round = 0; round < START_ROUNDS; round++) {
        pproc_rc_t result = pproc_start_poll(proc);
        if (result != PPROC_AGAIN) return result == PPROC_OK;
        (void)poll(NULL, 0, 1);
    }
    return false;
}

static bool run_row(const procd_program *row, const char *number) {
    char option[] = "-rf";
    char fence[] = "--one-file-system";
    char end[] = "--";
    char name[] = "rm";
    char locale[] = "LC_ALL=C";
    char *words[] = {name, option, fence, end, last_word, NULL};
    char *environment[] = {locale, NULL};
    pproc_exit_t info = {0};
    pproc_t proc;
    int cwd = open("/", O_RDONLY);
    pproc_start_t spec = {row->path, words, environment, cwd, {0u, 0u, 0u}};
    bool done = false;
    (void)snprintf(last_word, sizeof last_word, "%s%s", row->templates[DISCARD_ROWS_TEMPLATES - 1].prefix, number);
    if (cwd >= 0 && pproc_init_real(&proc)) {
        done = starts(&proc, &spec) && ends(&proc, &info);
        (void)pproc_close(&proc);
    }
    if (cwd >= 0) (void)close(cwd);
    return done && info.status == 0 && info.signal_number == 0;
}

static bool rest_stays(void) {
    return there("/outside/file") && there("/runs/77/file");
}

static void check_removal(ctest_t *test) {
    discard_rows_spec spec = {.remove = remove_path, .work = root};
    CHECK(test, discard_rows_build(&spec, &rows));
    CHECK(test, there("/runs/7/link"));
    CHECK(test, run_row(&rows.rows[0], "7") && rest_stays());
    CHECK(test, !there("/runs/7"));
    CHECK(test, run_row(&rows.rows[0], "7") && rest_stays());
    CHECK(test, run_row(&rows.rows[1], "7") && rest_stays());
}

static void t_only_the_run_goes(ctest_t *test) {
    if (access(remove_path, X_OK) != 0) {
        (void)fprintf(stderr, "discard_real_test: skipped, no %s\n", remove_path);
        CHECK(test, true);
        return;
    }
    CHECK(test, make_tree());
    check_removal(test);
    remove_tree();
    CHECK(test, !there(""));
}

CTEST_SUITE("discard_real", {"only_the_run_goes", t_only_the_run_goes})
