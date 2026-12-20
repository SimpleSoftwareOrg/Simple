#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"

#define WAIT_MS 3000

static bool tmpdir_base_fits(const char *base, char dir[PUNIX_PATH_MAX + 1u]) {
    if (base == NULL || base[0] != '/') {
        return false;
    }
    int written = snprintf(dir, PUNIX_PATH_MAX + 1u, "%s/pu.XXXXXX", base);
    return written > 0 && (size_t)written + PUNIX_STAGE_EXTRA + 8u <= PUNIX_PATH_MAX;
}

static bool make_short_tmpdir(ctest_t *test, char dir[PUNIX_PATH_MAX + 1u]) {
    const char *base = getenv("TMPDIR");
    if (tmpdir_base_fits(base, dir)) {
        if (mkdtemp(dir) != NULL) {
            return true;
        }
        fprintf(stderr, "posix_unix real_test: mkdtemp failed under TMPDIR: %s\n", strerror(errno));
        dir[0] = '\0';
        CHECK(test, false);
        return false;
    }
    int written = snprintf(dir, PUNIX_PATH_MAX + 1u, "/tmp/pu.XXXXXX");
    if (written <= 0 || (size_t)written + PUNIX_STAGE_EXTRA + 8u > PUNIX_PATH_MAX) {
        fprintf(stderr,
                "posix_unix real_test: /tmp template is too long for sun_path (%u bytes max including dir and socket names)\n",
                (unsigned)PUNIX_PATH_MAX);
        dir[0] = '\0';
        CHECK(test, false);
        return false;
    }
    if (mkdtemp(dir) == NULL) {
        fprintf(stderr, "posix_unix real_test: mkdtemp failed under /tmp: %s\n", strerror(errno));
        dir[0] = '\0';
        CHECK(test, false);
        return false;
    }
    return true;
}

static void cleanup_tmpdir(const char *dir, const char *path) {
    if (path != NULL && path[0] != '\0') {
        (void)unlink(path);
    }
    if (dir != NULL && dir[0] != '\0') {
        (void)rmdir(dir);
    }
}

static void join_path(char out[PUNIX_PATH_MAX + 1u], const char *dir, const char *name) {
    (void)snprintf(out, PUNIX_PATH_MAX + 1u, "%s/%s", dir, name);
}

static int client_to(const char *path) {
    int sock_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (sock_fd < 0) {
        return -1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    size_t len = strlen(path);
    if (len >= sizeof addr.sun_path) {
        close(sock_fd);
        return -1;
    }
    memcpy(addr.sun_path, path, len + 1u);
    if (connect(sock_fd, (const struct sockaddr *)&addr, sizeof addr) != 0) {
        close(sock_fd);
        return -1;
    }
    return sock_fd;
}

static bool readable(int sock_fd) {
    struct pollfd poll_one = {sock_fd, POLLIN, 0};
    return poll(&poll_one, 1, WAIT_MS) > 0;
}

static void check_round_trip(ctest_t *test, punix_t *listener, int client_fd) {
    CHECK_EQ_I64(test, punix_wait(listener, WAIT_MS), PUNIX_OK);
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, conn, 0);
    CHECK_EQ_I64(test, write(client_fd, "ping\n", 5), 5);
    CHECK_EQ_I64(test, punix_wait_conn(listener, conn, PUNIX_READABLE, WAIT_MS), PUNIX_OK);
    unsigned char buf[16];
    size_t io_len = 0;
    CHECK_EQ_I64(test, punix_recv(listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 5);
    CHECK_EQ_MEM(test, buf, 5, "ping\n", 5);
    CHECK_EQ_I64(test, punix_send(listener, conn, (punix_cbuf_t){"pong\n", 5}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 5);
    CHECK(test, readable(client_fd));
    CHECK_EQ_I64(test, read(client_fd, buf, 5), 5);
    CHECK_EQ_MEM(test, buf, 5, "pong\n", 5);
}

static void t_real_mode_and_round_trip(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(path, dir, "s.sock");
    punix_t listener;
    int32_t fds[6];
    int wfds[7];
    CHECK(test, punix_init_real(&listener, (punix_slots_t){fds, wfds, 6}));
    mode_t old_umask = umask(0000);
    punix_rc_t result = punix_listen(&listener, path, 0600);
    (void)umask(old_umask);
    CHECK_EQ_I64(test, result, PUNIX_OK);
    struct stat info;
    CHECK_EQ_I64(test, lstat(path, &info), 0);
    CHECK(test, S_ISSOCK(info.st_mode));
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0600);
    int client_fd = client_to(path);
    CHECK(test, client_fd >= 0);
    check_round_trip(test, &listener, client_fd);
    close(client_fd);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void check_listen_under_umask(ctest_t *test, const char *path, mode_t mask, uint32_t mode) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init_real(&listener, (punix_slots_t){fds, wfds, 2}));
    mode_t old_umask = umask(mask);
    punix_rc_t result = punix_listen(&listener, path, mode);
    (void)umask(old_umask);
    CHECK_EQ_I64(test, result, PUNIX_OK);
    struct stat info;
    CHECK_EQ_I64(test, lstat(path, &info), 0);
    CHECK(test, S_ISSOCK(info.st_mode));
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), mode);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void t_real_umask_0177_and_0000(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path_a[PUNIX_PATH_MAX + 1u];
    static char path_b[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(path_a, dir, "u1.sock");
    join_path(path_b, dir, "u2.sock");
    mode_t saved = umask(0022);
    check_listen_under_umask(test, path_a, 0177, 0600);
    check_listen_under_umask(test, path_b, 0000, 0640);
    (void)umask(saved);
    (void)unlink(path_a);
    cleanup_tmpdir(dir, path_b);
}

static void t_real_second_listener_refused_and_stale_replaced(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(path, dir, "s.sock");
    punix_t first;
    punix_t second;
    int32_t fds_first[2];
    int32_t fds_second[2];
    int wfds_first[3];
    int wfds_second[3];
    CHECK(test, punix_init_real(&first, (punix_slots_t){fds_first, wfds_first, 2}));
    CHECK(test, punix_init_real(&second, (punix_slots_t){fds_second, wfds_second, 2}));
    CHECK_EQ_I64(test, punix_listen(&first, path, 0600), PUNIX_OK);
    CHECK_EQ_I64(test, punix_listen(&second, path, 0600), PUNIX_INUSE);
    CHECK(test, !punix_is_listening(&second));
    CHECK_EQ_I64(test, punix_close(&first), PUNIX_OK);
    CHECK_EQ_I64(test, punix_listen(&second, path, 0640), PUNIX_OK);
    struct stat info;
    CHECK_EQ_I64(test, lstat(path, &info), 0);
    CHECK(test, S_ISSOCK(info.st_mode));
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0640);
    CHECK_EQ_I64(test, punix_close(&second), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void t_real_non_socket_and_long_path_refused(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    static char longp[PUNIX_PATH_MAX + 2u];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(path, dir, "reg");
    int file_fd = open(path, O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
    CHECK(test, file_fd >= 0 && write(file_fd, "keep", 4) == 4 && close(file_fd) == 0);
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init_real(&listener, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, path, 0600), PUNIX_NOTSOCK);
    struct stat info;
    CHECK_EQ_I64(test, lstat(path, &info), 0);
    CHECK(test, S_ISREG(info.st_mode));
    CHECK_EQ_I64(test, info.st_size, 4);
    memset(longp, 'x', sizeof longp);
    longp[0] = '/';
    longp[PUNIX_PATH_MAX + 1u] = '\0';
    CHECK_EQ_I64(test, punix_listen(&listener, longp, 0600), PUNIX_ARG);
    cleanup_tmpdir(dir, path);
}

static bool write_text_file(const char *path, const char *data, size_t len) {
    int file_fd = open(path, O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
    if (file_fd < 0) {
        return false;
    }
    bool ok_write = write(file_fd, data, len) == (ssize_t)len;
    return close(file_fd) == 0 && ok_write;
}

static bool read_text_file(const char *path, char *buf, size_t len) {
    int file_fd = open(path, O_RDONLY | O_CLOEXEC);
    if (file_fd < 0) {
        return false;
    }
    bool ok_read = read(file_fd, buf, len) == (ssize_t)len;
    return close(file_fd) == 0 && ok_read;
}

static void t_real_rename_noreplace(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char src[PUNIX_PATH_MAX + 1u];
    static char dst[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(src, dir, "src");
    join_path(dst, dir, "dst");
    CHECK(test, write_text_file(src, "new", 3));
    CHECK(test, write_text_file(dst, "old", 3));
    CHECK_EQ_I64(test, punix_sys_libc.rename(NULL, src, dst), -(int64_t)EEXIST);
    char buf[8] = {0};
    CHECK(test, read_text_file(dst, buf, 3));
    CHECK_EQ_MEM(test, buf, 3, "old", 3);
    (void)unlink(src);
    cleanup_tmpdir(dir, dst);
}

static void connect_and_accept_all(ctest_t *test, punix_t *listener, const char *path, int *clients) {
    for (uint32_t index = 0; index < PUNIX_MAX_CONN; index++) {
        clients[index] = client_to(path);
        CHECK(test, clients[index] >= 0);
        uint32_t conn = 99;
        CHECK_EQ_I64(test, punix_wait(listener, WAIT_MS), PUNIX_OK);
        CHECK_EQ_I64(test, punix_accept(listener, &conn), PUNIX_OK);
        CHECK_EQ_U64(test, conn, index);
    }
}

static void t_real_wait_at_max_conn(ctest_t *test) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    static int32_t fds[PUNIX_MAX_CONN];
    static int wfds[PUNIX_MAX_CONN + 1u];
    static int clients[PUNIX_MAX_CONN];
    if (!make_short_tmpdir(test, dir)) {
        return;
    }
    join_path(path, dir, "m.sock");
    punix_t listener;
    memset(clients, -1, sizeof clients);
    CHECK(test, punix_init_real(&listener, (punix_slots_t){fds, wfds, PUNIX_MAX_CONN}));
    CHECK_EQ_I64(test, punix_listen(&listener, path, 0600), PUNIX_OK);
    connect_and_accept_all(test, &listener, path, clients);
    CHECK_EQ_I64(test, punix_wait(&listener, 0), PUNIX_AGAIN);
    CHECK_EQ_I64(test, write(clients[PUNIX_MAX_CONN - 1u], "x", 1), 1);
    CHECK_EQ_I64(test, punix_wait(&listener, WAIT_MS), PUNIX_OK);
    for (uint32_t index = 0; index < PUNIX_MAX_CONN; index++) {
        if (clients[index] >= 0) {
            close(clients[index]);
        }
    }
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void t_real_tmpdir_selection(ctest_t *test) {
    char dir[PUNIX_PATH_MAX + 1u];
    char long_base[PUNIX_PATH_MAX + 2u];
    memset(long_base, 'a', sizeof long_base);
    long_base[0] = '/';
    long_base[PUNIX_PATH_MAX + 1u] = '\0';
    CHECK(test, !tmpdir_base_fits(NULL, dir));
    CHECK(test, !tmpdir_base_fits("", dir));
    CHECK(test, !tmpdir_base_fits("relative/dir", dir));
    CHECK(test, !tmpdir_base_fits(long_base, dir));
    CHECK(test, tmpdir_base_fits("/tmp", dir));
    CHECK_EQ_STR(test, dir, "/tmp/pu.XXXXXX");
}

CTEST_SUITE("posix_unix_real",
    {"real_mode_and_round_trip", t_real_mode_and_round_trip},
    {"real_umask_0177_and_0000", t_real_umask_0177_and_0000},
    {"real_second_listener_refused_and_stale_replaced", t_real_second_listener_refused_and_stale_replaced},
    {"real_non_socket_and_long_path_refused", t_real_non_socket_and_long_path_refused},
    {"real_rename_noreplace", t_real_rename_noreplace},
    {"real_wait_at_max_conn", t_real_wait_at_max_conn},
    {"real_tmpdir_selection", t_real_tmpdir_selection})
