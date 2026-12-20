/* Scripted seam for posix_unix tests (see kit.h). */
#include <errno.h>
#include <string.h>

#include "lib/io/posix_unix/tests/kit.h"

ukit_t *posix_unix_kit_state(void) {
    static ukit_t kit;
    return &kit;
}

int *posix_unix_kit_token_ptr(void) {
    static int token;
    return &token;
}

static void copy_path(char dst[PUNIX_PATH_MAX + 1u], const char *src) {
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n > PUNIX_PATH_MAX) {
        n = PUNIX_PATH_MAX;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void add(int kind, int64_t a, int64_t b, const char *p1) {
    if (UK.nev < KU_EV_MAX) {
        ukev_t *e = &UK.ev[UK.nev++];
        e->kind = kind;
        e->a = a;
        e->b = b;
        copy_path(e->path, p1);
        e->path2[0] = '\0';
    }
}

static void add2(int kind, const char *p1, const char *p2) {
    if (UK.nev < KU_EV_MAX) {
        ukev_t *e = &UK.ev[UK.nev++];
        e->kind = kind;
        e->a = 0;
        e->b = 0;
        copy_path(e->path, p1);
        copy_path(e->path2, p2);
    }
}

static int64_t next(ukscript_t *s) {
    size_t i = s->calls < s->n ? s->calls : s->n - 1u;
    s->calls++;
    return s->v[i];
}

static void chk(void *ctx) {
    if (ctx != &uk_token) {
        UK.bad_ctx++;
    }
}

static int64_t f_socket(void *ctx) {
    chk(ctx);
    add(KU_SOCKET, 0, 0, NULL);
    return next(&UK.sock);
}

static int64_t f_bind(void *ctx, int fd, const char *path) {
    chk(ctx);
    add(KU_BIND, fd, 0, path);
    return next(&UK.bind);
}

static int64_t f_listen(void *ctx, int fd, int backlog) {
    chk(ctx);
    add(KU_LISTEN, fd, backlog, NULL);
    return next(&UK.listen);
}

static int64_t f_connect(void *ctx, int fd, const char *path) {
    chk(ctx);
    add(KU_CONNECT, fd, 0, path);
    return next(&UK.connect);
}

static int64_t f_lstat(void *ctx, const char *path) {
    chk(ctx);
    add(KU_LSTAT, 0, 0, path);
    return next(&UK.lstat);
}

static int64_t f_mkdir(void *ctx, const char *path) {
    chk(ctx);
    add(KU_MKDIR, 0, 0, path);
    return next(&UK.mkdir_priv);
}

static int64_t f_chmod(void *ctx, const char *path, uint32_t mode) {
    chk(ctx);
    UK.chmod_mode = mode;
    add(KU_CHMOD, (int64_t)mode, 0, path);
    return next(&UK.chmod);
}

static int64_t f_rename(void *ctx, const char *old_path, const char *new_path) {
    chk(ctx);
    add2(KU_RENAME, old_path, new_path);
    return next(&UK.rename);
}

static int64_t f_rename_move(void *ctx, const char *old_path, const char *new_path) {
    chk(ctx);
    add2(KU_RENAME_MOVE, old_path, new_path);
    return next(&UK.rename_move);
}

static int64_t f_unlink(void *ctx, const char *path) {
    chk(ctx);
    add(KU_UNLINK, 0, 0, path);
    return next(&UK.unlink);
}

static int64_t f_rmdir(void *ctx, const char *path) {
    chk(ctx);
    add(KU_RMDIR, 0, 0, path);
    return next(&UK.rmdir);
}

static int64_t f_accept(void *ctx, int fd) {
    chk(ctx);
    add(KU_ACCEPT, fd, 0, NULL);
    return next(&UK.accept);
}

static int64_t f_recv(void *ctx, int fd, void *buf, size_t cap) {
    chk(ctx);
    add(KU_RECV, fd, (int64_t)cap, NULL);
    int64_t v = next(&UK.recv);
    if (v <= 0) {
        return v;
    }
    size_t n = (uint64_t)v < cap ? (size_t)v : cap;
    for (size_t i = 0; i < n; i++) {
        ((unsigned char *)buf)[i] = UK.next_byte++;
    }
    return (int64_t)n;
}

static int64_t f_send(void *ctx, int fd, const void *buf, size_t len) {
    chk(ctx);
    add(KU_SEND, fd, (int64_t)len, NULL);
    int64_t v = next(&UK.send);
    if (v < 0) {
        return v;
    }
    size_t n = (uint64_t)v < len ? (size_t)v : len;
    if (UK.nsent + n <= KU_CAP_MAX) {
        memcpy(UK.sent + UK.nsent, buf, n);
        UK.nsent += n;
    }
    return (int64_t)n;
}

static int64_t f_close(void *ctx, int fd) {
    chk(ctx);
    add(KU_CLOSE, fd, 0, NULL);
    return next(&UK.close);
}

static int64_t f_wait(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    chk(ctx);
    add(KU_WAIT, (int64_t)n, (int64_t)timeout_ms, NULL);
    UK.wait_n = n < KU_WAIT_FDS ? n : KU_WAIT_FDS;
    for (size_t i = 0; i < UK.wait_n; i++) {
        UK.wait_fds[i] = fds[i];
    }
    return next(&UK.wait);
}

static int64_t f_waitfd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    chk(ctx);
    add(KU_WAITFD, fd, (int64_t)timeout_ms, NULL);
    UK.waitfd_write = want_write;
    return next(&UK.waitfd);
}

const punix_sys_t posix_unix_k_sys = {f_socket, f_bind,        f_listen, f_connect, f_lstat,  f_mkdir,
                                      f_chmod,  f_rename,      f_rename_move, f_unlink, f_rmdir, f_accept,
                                      f_recv,   f_send,        f_close,  f_wait,    f_waitfd};

void posix_unix_kit_set(ukscript_t *s, const int64_t *v, size_t n) {
    memcpy(s->v, v, n * sizeof *v);
    s->n = n;
    s->calls = 0;
}

void posix_unix_kit_reset(void) {
    memset(&UK, 0, sizeof UK);
    static const int64_t lfd[] = {KU_LFD};
    static const int64_t zero[] = {0};
    static const int64_t one[] = {1};
    static const int64_t noent[] = {-(int64_t)ENOENT};
    static const int64_t refused[] = {-(int64_t)ECONNREFUSED};
    static const int64_t acc[] = {20, 21, 22, 23, 24, 25, 26, 27};
    static const int64_t big[] = {INT64_MAX};
    posix_unix_kit_set(&UK.sock, lfd, 1);
    posix_unix_kit_set(&UK.bind, zero, 1);
    posix_unix_kit_set(&UK.listen, zero, 1);
    posix_unix_kit_set(&UK.connect, refused, 1);
    posix_unix_kit_set(&UK.lstat, noent, 1);
    posix_unix_kit_set(&UK.mkdir_priv, zero, 1);
    posix_unix_kit_set(&UK.chmod, zero, 1);
    posix_unix_kit_set(&UK.rename, zero, 1);
    posix_unix_kit_set(&UK.rename_move, zero, 1);
    posix_unix_kit_set(&UK.unlink, zero, 1);
    posix_unix_kit_set(&UK.rmdir, zero, 1);
    posix_unix_kit_set(&UK.accept, acc, sizeof acc / sizeof acc[0]);
    posix_unix_kit_set(&UK.recv, big, 1);
    posix_unix_kit_set(&UK.send, big, 1);
    posix_unix_kit_set(&UK.close, zero, 1);
    posix_unix_kit_set(&UK.wait, one, 1);
    posix_unix_kit_set(&UK.waitfd, one, 1);
}

size_t posix_unix_kit_count(int kind) {
    size_t c = 0;
    for (size_t i = 0; i < UK.nev; i++) {
        c += UK.ev[i].kind == kind;
    }
    return c;
}

int posix_unix_kit_matches(const int *kinds, size_t n) {
    if (n != UK.nev) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        if (UK.ev[i].kind != kinds[i]) {
            return 0;
        }
    }
    return 1;
}

size_t ukit_closed(int64_t *out, size_t cap) {
    size_t n = 0;
    for (size_t i = 0; i < UK.nev && n < cap; i++) {
        if (UK.ev[i].kind == KU_CLOSE) {
            out[n++] = UK.ev[i].a;
        }
    }
    return n;
}
