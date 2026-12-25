#define _DEFAULT_SOURCE
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/markpage/tests/markpage_kit.h"

enum { NOTE = 40, NOTES = 1000, ROUNDS = 20, MOST = 9000 };

static char folder[1024];
static char path[1040];
static char other[1040];
static unsigned char room[MARKPAGE_NOTE_BYTES];

static void setup(ctest_t *test) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "%s/markpage.XXXXXX", base != NULL ? base : "/tmp");
    CHECK(test, mkdtemp(folder) != NULL);
    (void)snprintf(path, sizeof path, "%s/page", folder);
    (void)snprintf(other, sizeof other, "%s/other", folder);
}

static void teardown(ctest_t *test) {
    (void)unlink(path);
    (void)unlink(other);
    CHECK_EQ_I64(test, rmdir(folder), 0);
}

static bool put_numbered(markpage *page, uint64_t number) {
    unsigned char note[NOTE];
    memset(note, (int)(number % 256), sizeof note);
    memcpy(note, &number, sizeof number);
    return markpage_put(page, note, sizeof note);
}

static uint64_t numbered(markpage *page) {
    uint64_t number = 0;
    if (markpage_get(page, room, sizeof room) != NOTE) return 0;
    memcpy(&number, room, sizeof number);
    for (uint32_t index = sizeof number; index < NOTE; index++) {
        if (room[index] != number % 256) return 0;
    }
    return number;
}

static void write_for_ever(int ready, bool goes_on) {
    static markpage page;
    uint64_t number = 1;
    if (!markpage_open(&page, path)) _exit(1);
    while (number <= NOTES) {
        if (!put_numbered(&page, number++)) _exit(1);
    }
    if (write(ready, "r", 1) != 1) _exit(1);
    while (goes_on) (void)put_numbered(&page, number++);
    for (;;) (void)pause();
}

static void run_and_kill(ctest_t *test, bool goes_on) {
    int ready[2];
    int status = 0;
    char byte;
    CHECK_EQ_I64(test, pipe(ready), 0);
    pid_t child = fork();
    if (child == 0) write_for_ever(ready[1], goes_on);
    (void)close(ready[1]);
    CHECK_EQ_I64(test, read(ready[0], &byte, 1), 1);
    (void)close(ready[0]);
    CHECK(test, child > 0 && kill(child, SIGKILL) == 0);
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    CHECK(test, WIFSIGNALED(status));
}

static void t_a_note_outlives_a_killed_process(ctest_t *test) {
    markpage page;
    setup(test);
    run_and_kill(test, false);
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_U64(test, numbered(&page), NOTES);
    markpage_close(&page);
    teardown(test);
}

static void t_a_process_killed_while_it_writes(ctest_t *test) {
    setup(test);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        markpage page;
        run_and_kill(test, true);
        CHECK(test, markpage_open(&page, path));
        CHECK(test, numbered(&page) >= NOTES);
        CHECK(test, page.number == numbered(&page));
        markpage_close(&page);
        CHECK_EQ_I64(test, unlink(path), 0);
    }
    teardown(test);
}

static void make_file(ctest_t *test, size_t count) {
    static unsigned char bytes[MOST];
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    memset(bytes, 0xFF, sizeof bytes);
    CHECK(test, descriptor >= 0);
    CHECK(test, write(descriptor, bytes, count) == (ssize_t)count);
    (void)close(descriptor);
}

static void check_empty_page(ctest_t *test) {
    static const unsigned char zeros[MARKPAGE_BYTES];
    markpage page;
    struct stat info;
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_I64(test, stat(path, &info), 0);
    CHECK_EQ_I64(test, info.st_size, MARKPAGE_BYTES);
    CHECK_EQ_U64(test, info.st_mode & 0777u, 0600);
    CHECK(test, page.bytes != NULL && memcmp(page.bytes, zeros, sizeof zeros) == 0);
    CHECK_EQ_U64(test, markpage_get(&page, room, sizeof room), 0);
    CHECK(test, put_numbered(&page, 5));
    markpage_close(&page);
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_U64(test, numbered(&page), 5);
    markpage_close(&page);
}

static void t_the_file_has_one_page(ctest_t *test) {
    static const size_t sizes[] = {0, 1, 4095, 4097, MOST};
    setup(test);
    check_empty_page(test);
    for (size_t row = 0; row < sizeof sizes / sizeof sizes[0]; row++) {
        make_file(test, sizes[row]);
        check_empty_page(test);
    }
    teardown(test);
}

static void t_a_page_of_other_bytes_has_no_note(ctest_t *test) {
    markpage page;
    setup(test);
    make_file(test, MARKPAGE_BYTES);
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_U64(test, markpage_get(&page, room, sizeof room), 0);
    CHECK(test, put_numbered(&page, 6));
    CHECK_EQ_U64(test, numbered(&page), 6);
    markpage_close(&page);
    teardown(test);
}

static void check_refused(ctest_t *test, const char *name) {
    static unsigned char stale[MARKPAGE_BYTES + 1];
    markpage page = {.bytes = stale + 1, .number = 9, .mapped = true};
    CHECK(test, !markpage_open(&page, name));
    CHECK(test, !put_numbered(&page, 7));
    CHECK_EQ_U64(test, markpage_get(&page, room, sizeof room), 0);
    markpage_close(&page);
}

static void t_a_page_that_cannot_be_opened(ctest_t *test) {
    static char missing[1060];
    markpage page;
    setup(test);
    (void)snprintf(missing, sizeof missing, "%s/no/page", folder);
    check_refused(test, missing);
    check_refused(test, folder);
    CHECK(test, markpage_open(&page, path));
    markpage_close(&page);
    CHECK_EQ_I64(test, symlink(path, other), 0);
    check_refused(test, other);
    CHECK_EQ_I64(test, unlink(other), 0);
    CHECK_EQ_I64(test, mkfifo(other, 0600), 0);
    check_refused(test, other);
    teardown(test);
}

static void open_without_room(void) {
    static const struct rlimit none = {.rlim_cur = 0, .rlim_max = 0};
    markpage page;
    if (setrlimit(RLIMIT_AS, &none) != 0) _exit(2);
    if (markpage_open(&page, path) || put_numbered(&page, 1)) _exit(1);
    _exit(0);
}

static void t_a_page_without_room_in_memory_stays_closed(ctest_t *test) {
    int status = -1;
    setup(test);
    pid_t child = fork();
    if (child == 0) open_without_room();
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK_EQ_I64(test, access(path, F_OK), 0);
    teardown(test);
}

static int free_descriptor(void) {
    int descriptor = open("/dev/null", O_RDONLY);
    (void)close(descriptor);
    return descriptor;
}

static void t_close_keeps_only_the_file(ctest_t *test) {
    int before = free_descriptor();
    unsigned char *mapping;
    markpage page;
    setup(test);
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_I64(test, free_descriptor(), before);
    CHECK(test, put_numbered(&page, 8));
    mapping = page.bytes;
    CHECK_EQ_I64(test, msync(mapping, MARKPAGE_BYTES, MS_ASYNC), 0);
    markpage_close(&page);
    CHECK_EQ_I64(test, msync(mapping, MARKPAGE_BYTES, MS_ASYNC), -1);
    markpage_close(&page);
    CHECK_EQ_U64(test, markpage_get(&page, room, sizeof room), 0);
    CHECK(test, markpage_open(&page, path));
    CHECK_EQ_U64(test, numbered(&page), 8);
    markpage_close(&page);
    teardown(test);
}

CTEST_SUITE("markpage_file",
            {"a_note_outlives_a_killed_process", t_a_note_outlives_a_killed_process},
            {"a_process_killed_while_it_writes", t_a_process_killed_while_it_writes},
            {"the_file_has_one_page", t_the_file_has_one_page},
            {"a_page_of_other_bytes_has_no_note", t_a_page_of_other_bytes_has_no_note},
            {"a_page_that_cannot_be_opened", t_a_page_that_cannot_be_opened},
            {"a_page_without_room_in_memory_stays_closed", t_a_page_without_room_in_memory_stays_closed},
            {"close_keeps_only_the_file", t_close_keeps_only_the_file})
