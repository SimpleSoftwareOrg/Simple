#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/foreign.h"

typedef struct foreign_bench {
    char dir[PATH_MAX];
    int32_t saved_dir;
    posix_fs_t folder;
    posix_fs_foreign reader;
    posix_fs_foreign_sys sys;
    const char *swap_before_look;
    const char *swap_before_read;
    uint64_t said_size;
    unsigned char bytes[64];
    ports_foreign_room room;
} foreign_bench;

static foreign_bench foreign_case;
static const char foreign_name[] = "shot.png";
static const char foreign_old[] = "the picture";
static const char foreign_secret[] = "not for you";

static bool foreign_write(const char *name, const char *text) {
    int32_t file = open(name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (file < 0) return false;
    size_t len = strlen(text);
    ssize_t wrote = write(file, text, len);
    return close(file) == 0 && wrote >= 0 && (size_t)wrote == len;
}

static void foreign_swap(const char **from) {
    if (*from == NULL) return;
    if (rename(*from, foreign_name) != 0) abort();
    *from = NULL;
}

static int64_t foreign_look_late(void *context, int32_t file, posix_fs_foreign_look *out_look) {
    foreign_swap(&foreign_case.swap_before_look);
    int64_t result = posix_fs_foreign_libc.look(context, file, out_look);
    if (foreign_case.said_size != 0u) out_look->size = foreign_case.said_size;
    return result;
}

static int64_t foreign_read_late(void *context, int32_t file, void *bytes, size_t len) {
    foreign_swap(&foreign_case.swap_before_read);
    return posix_fs_foreign_libc.read(context, file, bytes, len);
}

static void foreign_enter(ctest_t *test) {
    const char *base = getenv("TMPDIR");
    memset(&foreign_case, 0, sizeof foreign_case);
    int32_t printed = snprintf(foreign_case.dir, sizeof foreign_case.dir, "%s/foreign.XXXXXX", base == NULL || base[0] == '\0' ? "." : base);
    CHECK(test, printed > 0 && (uint64_t)printed < sizeof foreign_case.dir);
    foreign_case.saved_dir = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    CHECK(test, foreign_case.saved_dir >= 0);
    CHECK(test, mkdtemp(foreign_case.dir) != NULL);
    CHECK_EQ_I64(test, chdir(foreign_case.dir), 0);
    CHECK_EQ_I64(test, mkdir("in", 0700u), 0);
    CHECK_EQ_I64(test, posix_fs_open(&foreign_case.folder, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){"in", 0700u}), PORTS_KFS_OK);
    CHECK(test, foreign_write("secret.txt", foreign_secret));
    CHECK_EQ_I64(test, chdir("in"), 0);
    foreign_case.sys = posix_fs_foreign_libc;
    foreign_case.sys.look = foreign_look_late;
    foreign_case.sys.read = foreign_read_late;
    foreign_case.reader = (posix_fs_foreign){.folder = &foreign_case.folder, .sys = &foreign_case.sys};
    foreign_case.room = (ports_foreign_room){.bytes = foreign_case.bytes, .cap = sizeof foreign_case.bytes};
}

static ports_foreign_err foreign_read(void) {
    ports_foreign port = posix_fs_foreign_port(&foreign_case.reader);
    return port.ops->read_once(port.context, core_str_from_cstr(foreign_name), &foreign_case.room);
}

static void foreign_leave(ctest_t *test) {
    (void)unlink(foreign_name);
    CHECK_EQ_I64(test, chdir(".."), 0);
    posix_fs_close(&foreign_case.folder);
    CHECK_EQ_I64(test, unlink("secret.txt"), 0);
    CHECK_EQ_I64(test, rmdir("in"), 0);
    CHECK_EQ_I64(test, fchdir(foreign_case.saved_dir), 0);
    CHECK_EQ_I64(test, close(foreign_case.saved_dir), 0);
    CHECK_EQ_I64(test, rmdir(foreign_case.dir), 0);
}

static void foreign_nothing_read(ctest_t *test, ports_foreign_err want) {
    static const unsigned char untouched[64] = {0};
    CHECK_EQ_I64(test, foreign_read(), want);
    CHECK_EQ_U64(test, foreign_case.room.len, 0u);
    CHECK_EQ_MEM(test, foreign_case.bytes, sizeof foreign_case.bytes, untouched, sizeof untouched);
}

static void t_a_plain_file_is_read_whole(ctest_t *test) {
    foreign_enter(test);
    CHECK(test, foreign_write(foreign_name, foreign_old));
    CHECK_EQ_I64(test, foreign_read(), PORTS_FOREIGN_OK);
    CHECK_EQ_MEM(test, foreign_case.bytes, foreign_case.room.len, foreign_old, strlen(foreign_old));
    foreign_leave(test);
}

static void t_a_missing_file_is_not_found(ctest_t *test) {
    foreign_enter(test);
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_FOUND);
    foreign_leave(test);
}

static void t_a_link_to_another_file_is_not_followed(ctest_t *test) {
    foreign_enter(test);
    CHECK_EQ_I64(test, symlink("../secret.txt", foreign_name), 0);
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_PLAIN);
    foreign_leave(test);
}

static void t_a_second_name_of_another_file_is_refused(ctest_t *test) {
    foreign_enter(test);
    CHECK_EQ_I64(test, link("../secret.txt", foreign_name), 0);
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_PLAIN);
    foreign_leave(test);
}

static void t_a_named_pipe_is_refused_without_waiting(ctest_t *test) {
    foreign_enter(test);
    CHECK_EQ_I64(test, mkfifo(foreign_name, 0600u), 0);
    (void)alarm(5u);
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_PLAIN);
    CHECK(test, alarm(0u) > 0u);
    foreign_leave(test);
}

static void t_a_folder_is_refused(ctest_t *test) {
    foreign_enter(test);
    CHECK_EQ_I64(test, mkdir(foreign_name, 0700u), 0);
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_PLAIN);
    CHECK_EQ_I64(test, rmdir(foreign_name), 0);
    foreign_leave(test);
}

static void t_a_huge_file_is_refused_unread(ctest_t *test) {
    foreign_enter(test);
    CHECK(test, foreign_write(foreign_name, foreign_old));
    CHECK_EQ_I64(test, truncate(foreign_name, (off_t)1 << 21), 0);
    foreign_nothing_read(test, PORTS_FOREIGN_E_TOO_BIG);
    foreign_case.said_size = UINT64_MAX;
    foreign_nothing_read(test, PORTS_FOREIGN_E_TOO_BIG);
    foreign_leave(test);
}

static void t_the_limit_is_exact(ctest_t *test) {
    foreign_enter(test);
    CHECK(test, foreign_write(foreign_name, foreign_old));
    CHECK_EQ_I64(test, truncate(foreign_name, 65), 0);
    foreign_nothing_read(test, PORTS_FOREIGN_E_TOO_BIG);
    CHECK_EQ_I64(test, truncate(foreign_name, 64), 0);
    CHECK_EQ_I64(test, foreign_read(), PORTS_FOREIGN_OK);
    CHECK_EQ_U64(test, foreign_case.room.len, 64u);
    foreign_leave(test);
}

static void t_a_file_swapped_before_the_look_is_refused(ctest_t *test) {
    foreign_enter(test);
    CHECK(test, foreign_write(foreign_name, foreign_old));
    CHECK(test, foreign_write("other.png", foreign_secret));
    foreign_case.swap_before_look = "other.png";
    foreign_nothing_read(test, PORTS_FOREIGN_E_NOT_PLAIN);
    foreign_leave(test);
}

static void t_a_file_swapped_after_the_look_changes_nothing(ctest_t *test) {
    foreign_enter(test);
    CHECK(test, foreign_write(foreign_name, foreign_old));
    CHECK(test, foreign_write("other.png", foreign_secret));
    foreign_case.swap_before_read = "other.png";
    CHECK_EQ_I64(test, foreign_read(), PORTS_FOREIGN_OK);
    CHECK_EQ_MEM(test, foreign_case.bytes, foreign_case.room.len, foreign_old, strlen(foreign_old));
    foreign_leave(test);
}

static void t_a_path_is_no_name(ctest_t *test) {
    foreign_enter(test);
    ports_foreign port = posix_fs_foreign_port(&foreign_case.reader);
    CHECK_EQ_I64(test, port.ops->read_once(port.context, core_str_from_cstr("../secret.txt"), &foreign_case.room), PORTS_FOREIGN_E_ARG);
    CHECK_EQ_I64(test, port.ops->read_once(port.context, core_str_from_cstr(foreign_name), NULL), PORTS_FOREIGN_E_ARG);
    CHECK_EQ_I64(test, port.ops->read_once(NULL, core_str_from_cstr(foreign_name), &foreign_case.room), PORTS_FOREIGN_E_ARG);
    foreign_leave(test);
}

CTEST_SUITE("posix_fs_foreign",
            {"a_plain_file_is_read_whole", t_a_plain_file_is_read_whole},
            {"a_missing_file_is_not_found", t_a_missing_file_is_not_found},
            {"a_link_to_another_file_is_not_followed", t_a_link_to_another_file_is_not_followed},
            {"a_second_name_of_another_file_is_refused", t_a_second_name_of_another_file_is_refused},
            {"a_named_pipe_is_refused_without_waiting", t_a_named_pipe_is_refused_without_waiting},
            {"a_folder_is_refused", t_a_folder_is_refused},
            {"a_huge_file_is_refused_unread", t_a_huge_file_is_refused_unread},
            {"the_limit_is_exact", t_the_limit_is_exact},
            {"a_file_swapped_before_the_look_is_refused", t_a_file_swapped_before_the_look_is_refused},
            {"a_file_swapped_after_the_look_changes_nothing", t_a_file_swapped_after_the_look_changes_nothing},
            {"a_path_is_no_name", t_a_path_is_no_name})
