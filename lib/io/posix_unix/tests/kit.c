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
    size_t len = strlen(src);
    if (len > PUNIX_PATH_MAX) {
        len = PUNIX_PATH_MAX;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void add_event(int kind, int64_t arg_a, int64_t arg_b, const char *path1) {
    if (UK.num_events < KU_EV_MAX) {
        ukev_t *ev_item = &UK.events[UK.num_events++];
        ev_item->kind = kind;
        ev_item->arg_a = arg_a;
        ev_item->arg_b = arg_b;
        copy_path(ev_item->path, path1);
        ev_item->path2[0] = '\0';
    }
}

static void add_event2(int kind, const char *path1, const char *path2) {
    if (UK.num_events < KU_EV_MAX) {
        ukev_t *ev_item = &UK.events[UK.num_events++];
        ev_item->kind = kind;
        ev_item->arg_a = 0;
        ev_item->arg_b = 0;
        copy_path(ev_item->path, path1);
        copy_path(ev_item->path2, path2);
    }
}

static int64_t next_val(ukscript_t *script) {
    size_t index = script->calls < script->count ? script->calls : script->count - 1u;
    script->calls++;
    return script->vals[index];
}

static void check_ctx(void *ctx) {
    if (ctx != &uk_token) {
        UK.bad_ctx++;
    }
}

static int64_t fake_socket(void *ctx) {
    check_ctx(ctx);
    add_event(KU_SOCKET, 0, 0, NULL);
    return next_val(&UK.sock);
}

static int64_t fake_bind(void *ctx, int sock_fd, const char *path) {
    check_ctx(ctx);
    add_event(KU_BIND, sock_fd, 0, path);
    return next_val(&UK.bind);
}

static int64_t fake_listen(void *ctx, int sock_fd, int backlog) {
    check_ctx(ctx);
    add_event(KU_LISTEN, sock_fd, backlog, NULL);
    return next_val(&UK.listen);
}

static int64_t fake_connect(void *ctx, int sock_fd, const char *path) {
    check_ctx(ctx);
    add_event(KU_CONNECT, sock_fd, 0, path);
    return next_val(&UK.connect);
}

static int64_t fake_lstat(void *ctx, const char *path) {
    check_ctx(ctx);
    add_event(KU_LSTAT, 0, 0, path);
    return next_val(&UK.lstat);
}

static int64_t fake_mkdir(void *ctx, const char *path) {
    check_ctx(ctx);
    add_event(KU_MKDIR, 0, 0, path);
    return next_val(&UK.mkdir_priv);
}

static int64_t fake_chmod(void *ctx, const char *path, uint32_t mode) {
    check_ctx(ctx);
    UK.chmod_mode = mode;
    add_event(KU_CHMOD, (int64_t)mode, 0, path);
    return next_val(&UK.chmod);
}

static int64_t fake_rename(void *ctx, const char *old_path, const char *new_path) {
    check_ctx(ctx);
    add_event2(KU_RENAME, old_path, new_path);
    return next_val(&UK.rename);
}

static int64_t fake_rename_move(void *ctx, const char *old_path, const char *new_path) {
    check_ctx(ctx);
    add_event2(KU_RENAME_MOVE, old_path, new_path);
    return next_val(&UK.rename_move);
}

static int64_t fake_unlink(void *ctx, const char *path) {
    check_ctx(ctx);
    add_event(KU_UNLINK, 0, 0, path);
    return next_val(&UK.unlink);
}

static int64_t fake_rmdir(void *ctx, const char *path) {
    check_ctx(ctx);
    add_event(KU_RMDIR, 0, 0, path);
    return next_val(&UK.rmdir);
}

static int64_t fake_accept(void *ctx, int sock_fd) {
    check_ctx(ctx);
    add_event(KU_ACCEPT, sock_fd, 0, NULL);
    return next_val(&UK.accept);
}

static int64_t fake_recv(void *ctx, int sock_fd, void *buf, size_t cap) {
    check_ctx(ctx);
    add_event(KU_RECV, sock_fd, (int64_t)cap, NULL);
    int64_t val = next_val(&UK.recv);
    if (val <= 0) {
        return val;
    }
    size_t count = (uint64_t)val < cap ? (size_t)val : cap;
    for (size_t index = 0; index < count; index++) {
        ((unsigned char *)buf)[index] = UK.next_byte++;
    }
    return (int64_t)count;
}

static int64_t fake_send(void *ctx, int sock_fd, const void *buf, size_t len) {
    check_ctx(ctx);
    add_event(KU_SEND, sock_fd, (int64_t)len, NULL);
    int64_t val = next_val(&UK.send);
    if (val < 0) {
        return val;
    }
    size_t count = (uint64_t)val < len ? (size_t)val : len;
    if (UK.sent_len + count <= KU_CAP_MAX) {
        memcpy(UK.sent + UK.sent_len, buf, count);
        UK.sent_len += count;
    }
    return (int64_t)count;
}

static int64_t fake_close(void *ctx, int sock_fd) {
    check_ctx(ctx);
    add_event(KU_CLOSE, sock_fd, 0, NULL);
    return next_val(&UK.close);
}

static int64_t fake_wait(void *ctx, const int *fds, size_t count, uint32_t timeout_ms) {
    check_ctx(ctx);
    add_event(KU_WAIT, (int64_t)count, (int64_t)timeout_ms, NULL);
    UK.wait_count = count < KU_WAIT_FDS ? count : KU_WAIT_FDS;
    for (size_t index = 0; index < UK.wait_count; index++) {
        UK.wait_fds[index] = fds[index];
    }
    return next_val(&UK.wait);
}

static int64_t fake_waitfd(void *ctx, int sock_fd, bool want_write, uint32_t timeout_ms) {
    check_ctx(ctx);
    add_event(KU_WAITFD, sock_fd, (int64_t)timeout_ms, NULL);
    UK.waitfd_write = want_write;
    return next_val(&UK.waitfd);
}

const punix_sys_t posix_unix_k_sys = {fake_socket, fake_bind,        fake_listen, fake_connect, fake_lstat,  fake_mkdir,
                                      fake_chmod,  fake_rename,      fake_rename_move, fake_unlink, fake_rmdir, fake_accept,
                                      fake_recv,   fake_send,        fake_close,  fake_wait,    fake_waitfd};

void posix_unix_kit_set(ukscript_t *script, const int64_t *vals, size_t count) {
    memcpy(script->vals, vals, count * sizeof *vals);
    script->count = count;
    script->calls = 0;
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
    size_t count = 0;
    for (size_t index = 0; index < UK.num_events; index++) {
        count += UK.events[index].kind == kind;
    }
    return count;
}

int posix_unix_kit_matches(const int *kinds, size_t count) {
    if (count != UK.num_events) {
        return 0;
    }
    for (size_t index = 0; index < count; index++) {
        if (UK.events[index].kind != kinds[index]) {
            return 0;
        }
    }
    return 1;
}

size_t ukit_closed(int64_t *out, size_t cap) {
    size_t count = 0;
    for (size_t index = 0; index < UK.num_events && count < cap; index++) {
        if (UK.events[index].kind == KU_CLOSE) {
            out[count++] = UK.events[index].arg_a;
        }
    }
    return count;
}
