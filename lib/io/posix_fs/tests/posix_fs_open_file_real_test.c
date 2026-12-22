#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"

static char pfo_dir[PATH_MAX];
static int32_t pfo_saved_dir = -1;

static bool pfo_enter(void) {
    const char *base = getenv("TMPDIR");
    int32_t printed = snprintf(pfo_dir, sizeof pfo_dir, "%s/pfo.XXXXXX", base == NULL || base[0] == '\0' ? "." : base);
    if (printed <= 0 || (uint64_t)printed >= sizeof pfo_dir) return false;
    pfo_saved_dir = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (pfo_saved_dir < 0) return false;
    return mkdtemp(pfo_dir) != NULL && chdir(pfo_dir) == 0;
}

static void pfo_leave(ctest_t *test) {
    CHECK_EQ_I64(test, fchdir(pfo_saved_dir), 0);
    CHECK_EQ_I64(test, close(pfo_saved_dir), 0);
    pfo_saved_dir = -1;
    CHECK_EQ_I64(test, rmdir(pfo_dir), 0);
}

static bool pfo_write(const char *name) {
    int32_t descriptor = open(name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (descriptor < 0) return false;
    bool wrote = write(descriptor, "key", 3u) == 3;
    return close(descriptor) == 0 && wrote;
}

static int64_t pfo_flags_of(int64_t descriptor) {
    if (descriptor < 0 || descriptor > INT_MAX) return -1;
    return fcntl(descriptor & INT_MAX, F_GETFD);
}

static void t_a_bad_path_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, posix_fs_open_file(NULL), -(int64_t)EINVAL);
    CHECK_EQ_I64(test, posix_fs_open_file(""), -(int64_t)EINVAL);
}

static void t_a_regular_file_opens_close_on_exec(ctest_t *test) {
    CHECK(test, pfo_enter());
    CHECK(test, pfo_write("key.txt"));
    int64_t descriptor = posix_fs_open_file("key.txt");
    CHECK(test, descriptor >= 0);
    CHECK_EQ_I64(test, pfo_flags_of(descriptor), FD_CLOEXEC);
    CHECK_EQ_I64(test, close(descriptor & INT_MAX), 0);
    CHECK_EQ_I64(test, posix_fs_open_file("missing.txt"), -(int64_t)ENOENT);
    CHECK_EQ_I64(test, unlink("key.txt"), 0);
    pfo_leave(test);
}

static void t_a_link_is_refused_and_a_fifo_does_not_block(ctest_t *test) {
    CHECK(test, pfo_enter());
    CHECK(test, pfo_write("key.txt"));
    CHECK_EQ_I64(test, symlink("key.txt", "link.txt"), 0);
    CHECK_EQ_I64(test, posix_fs_open_file("link.txt"), -(int64_t)ELOOP);
    CHECK_EQ_I64(test, mkfifo("pipe.txt", 0600u), 0);
    int64_t descriptor = posix_fs_open_file("pipe.txt");
    CHECK(test, descriptor >= 0);
    CHECK_EQ_I64(test, close(descriptor & INT_MAX), 0);
    CHECK_EQ_I64(test, unlink("pipe.txt"), 0);
    CHECK_EQ_I64(test, unlink("link.txt"), 0);
    CHECK_EQ_I64(test, unlink("key.txt"), 0);
    pfo_leave(test);
}

CTEST_SUITE("posix_fs_open_file",
            {"a_bad_path_is_refused", t_a_bad_path_is_refused},
            {"a_regular_file_opens_close_on_exec", t_a_regular_file_opens_close_on_exec},
            {"a_link_is_refused_and_a_fifo_does_not_block", t_a_link_is_refused_and_a_fifo_does_not_block})
