/* posix_unix: real AF_UNIX socket tests in a fresh temporary directory. Public header only. */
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

static bool make_short_tmpdir_from(ctest_t *t, const char *base, char dir[PUNIX_PATH_MAX + 1u]) {
    if (base != NULL && base[0] == '/') {
        int n = snprintf(dir, PUNIX_PATH_MAX + 1u, "%s/pu.XXXXXX", base);
        if (n > 0 && (size_t)n + PUNIX_STAGE_EXTRA + 8u <= PUNIX_PATH_MAX && mkdtemp(dir) != NULL) {
            return true;
        }
    }
    int n = snprintf(dir, PUNIX_PATH_MAX + 1u, "/tmp/pu.XXXXXX");
    if (n > 0 && (size_t)n + PUNIX_STAGE_EXTRA + 8u <= PUNIX_PATH_MAX && mkdtemp(dir) != NULL) {
        return true;
    }
    dir[0] = '\0';
    CHECK(t, false);
    return false;
}

static bool make_short_tmpdir(ctest_t *t, char dir[PUNIX_PATH_MAX + 1u]) {
    return make_short_tmpdir_from(t, getenv("TMPDIR"), dir);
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
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    size_t n = strlen(path);
    if (n >= sizeof sa.sun_path) {
        close(fd);
        return -1;
    }
    memcpy(sa.sun_path, path, n + 1u);
    if (connect(fd, (const struct sockaddr *)&sa, sizeof sa) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool readable(int fd) {
    struct pollfd pf = {fd, POLLIN, 0};
    return poll(&pf, 1, WAIT_MS) > 0;
}

static void check_round_trip(ctest_t *t, punix_t *p, int cl) {
    CHECK_EQ_I64(t, punix_wait(p, WAIT_MS), PUNIX_OK);
    uint32_t c = 99;
    CHECK_EQ_I64(t, punix_accept(p, &c), PUNIX_OK);
    CHECK_EQ_U64(t, c, 0);
    CHECK_EQ_I64(t, write(cl, "ping\n", 5), 5);
    CHECK_EQ_I64(t, punix_wait_conn(p, c, PUNIX_READABLE, WAIT_MS), PUNIX_OK);
    unsigned char buf[16];
    size_t n = 0;
    CHECK_EQ_I64(t, punix_recv(p, c, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, buf, 5, "ping\n", 5);
    CHECK_EQ_I64(t, punix_send(p, c, (punix_cbuf_t){"pong\n", 5}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK(t, readable(cl));
    CHECK_EQ_I64(t, read(cl, buf, 5), 5);
    CHECK_EQ_MEM(t, buf, 5, "pong\n", 5);
}

static void t_real_mode_and_round_trip(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(t, dir)) {
        return;
    }
    join_path(path, dir, "s.sock");
    punix_t p;
    int32_t fds[6];
    int wfds[7];
    CHECK(t, punix_init_real(&p, (punix_slots_t){fds, wfds, 6}));
    mode_t old_umask = umask(0000);
    punix_rc_t rc = punix_listen(&p, path, 0600);
    (void)umask(old_umask);
    CHECK_EQ_I64(t, rc, PUNIX_OK);
    struct stat st;
    CHECK_EQ_I64(t, lstat(path, &st), 0);
    CHECK(t, S_ISSOCK(st.st_mode));
    CHECK_EQ_U64(t, (uint64_t)(st.st_mode & 0777), 0600);
    int cl = client_to(path);
    CHECK(t, cl >= 0);
    check_round_trip(t, &p, cl);
    close(cl);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void t_real_second_listener_refused_and_stale_replaced(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(t, dir)) {
        return;
    }
    join_path(path, dir, "s.sock");
    punix_t a, b;
    int32_t fdsa[2], fdsb[2];
    int wfdsa[3], wfdsb[3];
    CHECK(t, punix_init_real(&a, (punix_slots_t){fdsa, wfdsa, 2}));
    CHECK(t, punix_init_real(&b, (punix_slots_t){fdsb, wfdsb, 2}));
    CHECK_EQ_I64(t, punix_listen(&a, path, 0600), PUNIX_OK);
    CHECK_EQ_I64(t, punix_listen(&b, path, 0600), PUNIX_INUSE);
    CHECK(t, !punix_is_listening(&b));
    CHECK_EQ_I64(t, punix_close(&a), PUNIX_OK);
    CHECK_EQ_I64(t, punix_listen(&b, path, 0640), PUNIX_OK);
    struct stat st;
    CHECK_EQ_I64(t, lstat(path, &st), 0);
    CHECK(t, S_ISSOCK(st.st_mode));
    CHECK_EQ_U64(t, (uint64_t)(st.st_mode & 0777), 0640);
    CHECK_EQ_I64(t, punix_close(&b), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void t_real_non_socket_and_long_path_refused(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    static char longp[PUNIX_PATH_MAX + 2u];
    if (!make_short_tmpdir(t, dir)) {
        return;
    }
    join_path(path, dir, "reg");
    int fd = open(path, O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
    CHECK(t, fd >= 0 && write(fd, "keep", 4) == 4 && close(fd) == 0);
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init_real(&p, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, path, 0600), PUNIX_NOTSOCK);
    struct stat st;
    CHECK_EQ_I64(t, lstat(path, &st), 0);
    CHECK(t, S_ISREG(st.st_mode));
    CHECK_EQ_I64(t, st.st_size, 4);
    memset(longp, 'x', sizeof longp);
    longp[0] = '/';
    longp[PUNIX_PATH_MAX + 1u] = '\0';
    CHECK_EQ_I64(t, punix_listen(&p, longp, 0600), PUNIX_ARG);
    cleanup_tmpdir(dir, path);
}

static bool write_text_file(const char *path, const char *data, size_t len) {
    int fd = open(path, O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
    if (fd < 0) {
        return false;
    }
    bool ok = write(fd, data, len) == (ssize_t)len;
    return close(fd) == 0 && ok;
}

static bool read_text_file(const char *path, char *buf, size_t len) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    bool ok = read(fd, buf, len) == (ssize_t)len;
    return close(fd) == 0 && ok;
}

static void t_real_rename_noreplace(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char src[PUNIX_PATH_MAX + 1u];
    static char dst[PUNIX_PATH_MAX + 1u];
    if (!make_short_tmpdir(t, dir)) {
        return;
    }
    join_path(src, dir, "src");
    join_path(dst, dir, "dst");
    CHECK(t, write_text_file(src, "new", 3));
    CHECK(t, write_text_file(dst, "old", 3));
    CHECK_EQ_I64(t, punix_sys_libc.rename(NULL, src, dst), -(int64_t)EEXIST);
    char buf[8] = {0};
    CHECK(t, read_text_file(dst, buf, 3));
    CHECK_EQ_MEM(t, buf, 3, "old", 3);
    (void)unlink(src);
    cleanup_tmpdir(dir, dst);
}

static void connect_and_accept_all(ctest_t *t, punix_t *p, const char *path, int *clients) {
    for (uint32_t i = 0; i < PUNIX_MAX_CONN; i++) {
        clients[i] = client_to(path);
        CHECK(t, clients[i] >= 0);
        uint32_t c = 99;
        CHECK_EQ_I64(t, punix_wait(p, WAIT_MS), PUNIX_OK);
        CHECK_EQ_I64(t, punix_accept(p, &c), PUNIX_OK);
        CHECK_EQ_U64(t, c, i);
    }
}

static void t_real_wait_at_max_conn(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    static char path[PUNIX_PATH_MAX + 1u];
    static int32_t fds[PUNIX_MAX_CONN];
    static int wfds[PUNIX_MAX_CONN + 1u];
    static int clients[PUNIX_MAX_CONN];
    if (!make_short_tmpdir(t, dir)) {
        return;
    }
    join_path(path, dir, "m.sock");
    punix_t p;
    memset(clients, -1, sizeof clients);
    CHECK(t, punix_init_real(&p, (punix_slots_t){fds, wfds, PUNIX_MAX_CONN}));
    CHECK_EQ_I64(t, punix_listen(&p, path, 0600), PUNIX_OK);
    connect_and_accept_all(t, &p, path, clients);
    CHECK_EQ_I64(t, punix_wait(&p, 0), PUNIX_AGAIN);
    CHECK_EQ_I64(t, write(clients[PUNIX_MAX_CONN - 1u], "x", 1), 1);
    CHECK_EQ_I64(t, punix_wait(&p, WAIT_MS), PUNIX_OK);
    for (uint32_t i = 0; i < PUNIX_MAX_CONN; i++) {
        if (clients[i] >= 0) {
            close(clients[i]);
        }
    }
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
    cleanup_tmpdir(dir, path);
}

static void t_real_tmpdir_fallback_abs(ctest_t *t) {
    static char dir[PUNIX_PATH_MAX + 1u];
    if (make_short_tmpdir_from(t, NULL, dir)) {
        CHECK(t, dir[0] == '/');
        cleanup_tmpdir(dir, NULL);
    }
}

CTEST_SUITE("posix_unix_real",
    {"real_mode_and_round_trip", t_real_mode_and_round_trip},
    {"real_second_listener_refused_and_stale_replaced", t_real_second_listener_refused_and_stale_replaced},
    {"real_non_socket_and_long_path_refused", t_real_non_socket_and_long_path_refused},
    {"real_rename_noreplace", t_real_rename_noreplace},
    {"real_wait_at_max_conn", t_real_wait_at_max_conn},
    {"real_tmpdir_fallback_abs", t_real_tmpdir_fallback_abs})
