#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"

static char pfl_dir_buf[PATH_MAX];
static int32_t pfl_saved_dir = -1;

static bool pfl_format_tmpdir(void) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        base = ".";
    }
    int32_t printed = snprintf(pfl_dir_buf, sizeof pfl_dir_buf, "%s/pfl.XXXXXX", base);
    return printed > 0 && (uint64_t)printed < sizeof pfl_dir_buf;
}

static bool pfl_enter_tmpdir(ctest_t *test) {
    if (!pfl_format_tmpdir()) {
        CHECK(test, false);
        return false;
    }
    pfl_saved_dir = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (pfl_saved_dir < 0) {
        CHECK(test, false);
        return false;
    }
    if (mkdtemp(pfl_dir_buf) == NULL || chdir(pfl_dir_buf) != 0) {
        (void)close(pfl_saved_dir);
        pfl_saved_dir = -1;
        CHECK(test, false);
        return false;
    }
    return true;
}

static void pfl_leave_tmpdir(ctest_t *test) {
    if (pfl_saved_dir >= 0) {
        CHECK_EQ_I64(test, fchdir(pfl_saved_dir), 0);
        CHECK_EQ_I64(test, close(pfl_saved_dir), 0);
        pfl_saved_dir = -1;
        CHECK_EQ_I64(test, rmdir(pfl_dir_buf), 0);
    }
}

static bool pfl_write_empty_file(const char *name, mode_t mode) {
    int32_t desc = open(name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode);
    if (desc < 0) {
        return false;
    }
    return close(desc) == 0;
}

static void t_posix_fs_lstat_args_and_missing(ctest_t *test) {
    posix_fs_lstat_info info = {99u, 99u};
    CHECK_EQ_I64(test, posix_fs_lstat(NULL, &info), POSIX_FS_LSTAT_ARG);
    CHECK_EQ_U64(test, info.owner_uid, 0u);
    CHECK_EQ_U64(test, info.mode, 0u);
    CHECK_EQ_I64(test, posix_fs_lstat("", &info), POSIX_FS_LSTAT_ARG);
    CHECK_EQ_I64(test, posix_fs_lstat("missing.lock", NULL), POSIX_FS_LSTAT_ARG);
    CHECK(test, pfl_enter_tmpdir(test));
    if (pfl_saved_dir < 0) {
        return;
    }
    CHECK_EQ_I64(test, posix_fs_lstat("missing.lock", &info), POSIX_FS_LSTAT_MISSING);
    pfl_leave_tmpdir(test);
}

static void t_posix_fs_lstat_regular_and_symlinks(ctest_t *test) {
    posix_fs_lstat_info info = {0u, 0u};
    CHECK(test, pfl_enter_tmpdir(test));
    if (pfl_saved_dir < 0) {
        return;
    }
    CHECK(test, pfl_write_empty_file("regular.lock", 0640u));
    CHECK_EQ_I64(test, symlink("regular.lock", "link.lock"), 0);
    CHECK_EQ_I64(test, symlink("absent.target", "dangling.lock"), 0);
    CHECK_EQ_I64(test, posix_fs_lstat("regular.lock", &info), POSIX_FS_LSTAT_REGULAR);
    CHECK_EQ_U64(test, info.owner_uid, geteuid());
    CHECK_EQ_I64(test, posix_fs_lstat("link.lock", &info), POSIX_FS_LSTAT_SYMLINK);
    CHECK_EQ_U64(test, info.owner_uid, 0u);
    CHECK_EQ_I64(test, posix_fs_lstat("dangling.lock", &info), POSIX_FS_LSTAT_SYMLINK);
    CHECK_EQ_I64(test, posix_fs_lstat("regular.lock/child", &info), POSIX_FS_LSTAT_IO);
    CHECK_EQ_I64(test, unlink("dangling.lock"), 0);
    CHECK_EQ_I64(test, unlink("link.lock"), 0);
    CHECK_EQ_I64(test, unlink("regular.lock"), 0);
    pfl_leave_tmpdir(test);
}

static void t_posix_fs_lstat_non_regular_and_perm(ctest_t *test) {
    posix_fs_lstat_info info = {0u, 0u};
    CHECK(test, pfl_enter_tmpdir(test));
    if (pfl_saved_dir < 0) {
        return;
    }
    CHECK_EQ_I64(test, mkdir("subdir", 0700u), 0);
    CHECK_EQ_I64(test, mkfifo("fifo.lock", 0600u), 0);
    CHECK_EQ_I64(test, posix_fs_lstat("subdir", &info), POSIX_FS_LSTAT_NOT_REGULAR);
    CHECK_EQ_I64(test, posix_fs_lstat("fifo.lock", &info), POSIX_FS_LSTAT_NOT_REGULAR);
    CHECK(test, pfl_write_empty_file("subdir/inner.lock", 0600u));
    CHECK_EQ_I64(test, chmod("subdir", 0000u), 0);
    posix_fs_lstat_rc perm_rc = posix_fs_lstat("subdir/inner.lock", &info);
    if (geteuid() != 0u) {
        CHECK_EQ_I64(test, perm_rc, POSIX_FS_LSTAT_PERM);
    } else {
        CHECK_EQ_I64(test, perm_rc, POSIX_FS_LSTAT_REGULAR);
    }
    CHECK_EQ_I64(test, chmod("subdir", 0700u), 0);
    CHECK_EQ_I64(test, unlink("subdir/inner.lock"), 0);
    CHECK_EQ_I64(test, unlink("fifo.lock"), 0);
    CHECK_EQ_I64(test, rmdir("subdir"), 0);
    pfl_leave_tmpdir(test);
}

CTEST_SUITE("posix_fs_lstat_real",
            {"posix_fs_lstat_args_and_missing", t_posix_fs_lstat_args_and_missing},
            {"posix_fs_lstat_regular_and_symlinks", t_posix_fs_lstat_regular_and_symlinks},
            {"posix_fs_lstat_non_regular_and_perm", t_posix_fs_lstat_non_regular_and_perm})
