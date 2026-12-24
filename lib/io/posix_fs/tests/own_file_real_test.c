#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/own_file.h"

static char own_folder[256];
static int32_t own_dir = -1;
static posix_fs_sys_t own_sys;

static bool own_begin(void) {
    const char *base = getenv("TMPDIR");
    const char *room = base != NULL && base[0] != '\0' ? base : ".";
    size_t len = strlen(room);
    static const char form[] = "/ownfile.XXXXXX";
    if (len + sizeof form > sizeof own_folder) return false;
    memcpy(own_folder, room, len);
    memcpy(own_folder + len, form, sizeof form);
    if (mkdtemp(own_folder) == NULL) return false;
    own_dir = open(own_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    own_sys = posix_fs_own_sys();
    int32_t file = openat(own_dir, "real", O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, (mode_t)0600);
    return own_dir >= 0 && file >= 0 && write(file, "old", 3u) == 3 && close(file) == 0;
}

static bool own_end(void) {
    static const char *const names[] = {"real", "way", "new"};
    for (uint32_t index = 0u; index < sizeof names / sizeof names[0]; index++) {
        (void)unlinkat(own_dir, names[index], 0);
        (void)unlinkat(own_dir, names[index], AT_REMOVEDIR);
    }
    return close(own_dir) == 0 && rmdir(own_folder) == 0;
}

static int64_t own_try(const char *name, posix_fs_open_kind_t kind) {
    int64_t result = own_sys.openat(NULL, own_dir, name, kind);
    if (result < 0) return result;
    return close(result & INT32_MAX) == 0 ? 0 : -(int64_t)EIO;
}

static bool own_real_is_old(void) {
    struct stat found;
    return fstatat(own_dir, "real", &found, 0) == 0 && found.st_size == 3;
}

static void t_a_plain_file_of_ours_is_opened(ctest_t *test) {
    struct stat found = {0};
    CHECK(test, own_begin());
    CHECK_EQ_I64(test, own_try("real", POSIX_FS_OPEN_READ), 0);
    CHECK_EQ_I64(test, own_try("none", POSIX_FS_OPEN_READ), -(int64_t)ENOENT);
    CHECK_EQ_I64(test, own_try("new", POSIX_FS_OPEN_TEMP), 0);
    CHECK_EQ_I64(test, fstatat(own_dir, "new", &found, 0), 0);
    CHECK_EQ_U64(test, found.st_mode & 0777u, 0600u);
    CHECK(test, own_end());
}

static void t_a_link_in_the_way_is_not_followed(ctest_t *test) {
    CHECK(test, own_begin());
    CHECK_EQ_I64(test, symlinkat("real", own_dir, "way"), 0);
    CHECK_EQ_I64(test, own_try("way", POSIX_FS_OPEN_READ), -(int64_t)ELOOP);
    CHECK_EQ_I64(test, own_try("way", POSIX_FS_OPEN_TEMP), -(int64_t)EEXIST);
    CHECK(test, own_real_is_old());
    CHECK(test, own_end());
}

static void t_a_new_file_is_never_an_old_one(ctest_t *test) {
    CHECK(test, own_begin());
    CHECK_EQ_I64(test, own_try("real", POSIX_FS_OPEN_TEMP), -(int64_t)EEXIST);
    CHECK(test, own_real_is_old());
    CHECK(test, own_end());
}

static void t_a_folder_and_a_pipe_are_no_file(ctest_t *test) {
    CHECK(test, own_begin());
    CHECK_EQ_I64(test, mkdirat(own_dir, "way", (mode_t)0700), 0);
    CHECK_EQ_I64(test, own_try("way", POSIX_FS_OPEN_READ), -(int64_t)EPERM);
    CHECK_EQ_I64(test, mkfifoat(own_dir, "new", (mode_t)0600), 0);
    CHECK_EQ_I64(test, own_try("new", POSIX_FS_OPEN_READ), -(int64_t)EPERM);
    CHECK(test, own_end());
}

static void t_no_other_way_to_open_exists(ctest_t *test) {
    CHECK(test, own_begin());
    CHECK_EQ_I64(test, own_try("real", POSIX_FS_OPEN_APPEND), -(int64_t)EPERM);
    CHECK_EQ_I64(test, own_try("new", POSIX_FS_OPEN_APPEND_NEW), -(int64_t)EPERM);
    CHECK_EQ_I64(test, own_try("new", POSIX_FS_OPEN_READ), -(int64_t)ENOENT);
    CHECK(test, own_end());
}

CTEST_SUITE("own_file_real",
            {"a_plain_file_of_ours_is_opened", t_a_plain_file_of_ours_is_opened},
            {"a_link_in_the_way_is_not_followed", t_a_link_in_the_way_is_not_followed},
            {"a_new_file_is_never_an_old_one", t_a_new_file_is_never_an_old_one},
            {"a_folder_and_a_pipe_are_no_file", t_a_folder_and_a_pipe_are_no_file},
            {"no_other_way_to_open_exists", t_no_other_way_to_open_exists})
