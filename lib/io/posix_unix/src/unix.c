/* posix_unix: a non-blocking Unix-domain stream listener over a const seam (see posix_unix.h). */
#include <errno.h>
#include <limits.h>
#include <string.h>

#include "lib/io/posix_unix/posix_unix.h"

#define PUNIX_STAGE_TRIES 256u

typedef struct stage_ctx_t {
    const char *path;
    uint32_t mode;
    char dir[PUNIX_PATH_MAX + 1u];
    char sock[PUNIX_PATH_MAX + 1u];
    char old[PUNIX_PATH_MAX + 1u];
} stage_ctx_t;

static int to_fd(int64_t v) {
    if (v < 0 || v > (int64_t)INT_MAX) {
        return -1;
    }
    int out = 0;
    int64_t rem = v;
    for (int bit = 1 << 30; bit != 0; bit >>= 1) {
        if (rem >= (int64_t)bit) {
            rem -= (int64_t)bit;
            out |= bit;
        }
    }
    return out;
}

static bool fs_seam_a_ok(const punix_sys_t *s) {
    return s->socket != NULL && s->bind != NULL && s->listen != NULL && s->connect != NULL;
}

static bool fs_seam_b_ok(const punix_sys_t *s) {
    bool a = s->lstat_kind != NULL && s->mkdir_priv != NULL && s->chmod != NULL && s->rename != NULL;
    return a && s->rename_move != NULL && s->unlink != NULL && s->rmdir != NULL;
}

static bool fs_seam_ok(const punix_sys_t *s) {
    return fs_seam_a_ok(s) && fs_seam_b_ok(s);
}

static bool io_seam_ok(const punix_sys_t *s) {
    bool a = s->accept != NULL && s->recv != NULL && s->send != NULL;
    bool b = s->close != NULL && s->wait_readable != NULL && s->wait_fd != NULL;
    return a && b;
}

static bool seam_complete(const punix_sys_t *s) {
    return fs_seam_ok(s) && io_seam_ok(s);
}

static void reset(punix_t *p) {
    p->lfd = -1;
    for (uint32_t i = 0; i < p->max_conn; i++) {
        p->fd[i] = -1;
    }
}

bool punix_init(punix_t *p, const punix_sys_t *sys, void *sys_ctx, punix_slots_t slots) {
    if (p == NULL || sys == NULL || slots.fds == NULL || slots.wait_fds == NULL || slots.count == 0u ||
        slots.count > PUNIX_MAX_CONN) {
        return false;
    }
    if (!seam_complete(sys)) {
        return false;
    }
    p->sys = sys;
    p->sys_ctx = sys_ctx;
    p->fd = slots.fds;
    p->wait_fds = slots.wait_fds;
    p->max_conn = slots.count;
    p->stage_seq = 0u;
    reset(p);
    return true;
}

bool punix_init_real(punix_t *p, punix_slots_t slots) {
    return punix_init(p, &punix_sys_libc, NULL, slots);
}

bool punix_is_listening(const punix_t *p) {
    return p != NULL && p->lfd >= 0;
}

bool punix_conn_open(const punix_t *p, uint32_t conn) {
    return p != NULL && p->fd != NULL && conn < p->max_conn && p->fd[conn] >= 0;
}

uint32_t punix_max_conn(const punix_t *p) {
    return p == NULL ? 0u : p->max_conn;
}

static punix_rc_t map_err(int64_t r) {
    return (r == -(int64_t)EAGAIN || r == -(int64_t)EINTR) ? PUNIX_AGAIN : PUNIX_NET;
}

static size_t parent_len(const char *path) {
    const char *slash = strrchr(path, '/');
    return (slash == NULL || slash == path) ? 0u : (size_t)(slash - path);
}

static bool valid_path(const char *path) {
    if (path == NULL || path[0] != '/') {
        return false;
    }
    size_t len = strlen(path);
    if (len == 0u || len > PUNIX_PATH_MAX || path[len - 1u] == '/') {
        return false;
    }
    return parent_len(path) + PUNIX_STAGE_EXTRA <= PUNIX_PATH_MAX;
}

static punix_rc_t probe_path(punix_t *p, const char *path) {
    int pfd = to_fd(p->sys->socket(p->sys_ctx));
    if (pfd < 0) {
        return PUNIX_NET;
    }
    int64_t cr = p->sys->connect(p->sys_ctx, pfd, path);
    (void)p->sys->close(p->sys_ctx, pfd);
    if (cr == 0 || cr == -(int64_t)EAGAIN || cr == -(int64_t)EINPROGRESS) {
        return PUNIX_INUSE;
    }
    if (cr == -(int64_t)ECONNREFUSED) {
        return PUNIX_OK;
    }
    return PUNIX_NET;
}

static punix_rc_t precheck_existing(punix_t *p, const char *path, bool *need_move) {
    *need_move = false;
    int64_t kind = p->sys->lstat_kind(p->sys_ctx, path);
    if (kind == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (kind == PUNIX_KIND_OTHER) {
        return PUNIX_NOTSOCK;
    }
    if (kind != PUNIX_KIND_SOCK) {
        return PUNIX_NET;
    }
    punix_rc_t rc = probe_path(p, path);
    if (rc == PUNIX_OK) {
        *need_move = true;
    }
    return rc;
}

static punix_rc_t restore_old(punix_t *p, const stage_ctx_t *st, punix_rc_t wanted) {
    int64_t rr = p->sys->rename(p->sys_ctx, st->old, st->path);
    if (rr < 0) {
        /* Keep st->old inside the private stage directory; never delete it. */
        return PUNIX_NET;
    }
    (void)p->sys->rmdir(p->sys_ctx, st->dir);
    return wanted;
}

static punix_rc_t judge_old(punix_t *p, const stage_ctx_t *st) {
    int64_t kind = p->sys->lstat_kind(p->sys_ctx, st->old);
    if (kind == PUNIX_KIND_OTHER) {
        return restore_old(p, st, PUNIX_NOTSOCK);
    }
    if (kind == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (kind != PUNIX_KIND_SOCK) {
        return restore_old(p, st, PUNIX_NET);
    }
    punix_rc_t rc = probe_path(p, st->old);
    if (rc != PUNIX_OK) {
        return restore_old(p, st, rc);
    }
    int64_t ur = p->sys->unlink(p->sys_ctx, st->old);
    return (ur < 0 && ur != -(int64_t)ENOENT) ? PUNIX_NET : PUNIX_OK;
}

static punix_rc_t move_and_judge(punix_t *p, const stage_ctx_t *st) {
    int64_t mr = p->sys->rename_move(p->sys_ctx, st->path, st->old);
    if (mr == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (mr < 0) {
        (void)p->sys->rmdir(p->sys_ctx, st->dir);
        return PUNIX_NET;
    }
    return judge_old(p, st);
}

static uint64_t mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

static void fmt_b36_2(char out[2], uint64_t v) {
    static const char alpha[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    uint64_t idx = v % (36u * 36u);
    out[0] = alpha[(idx / 36u) % 36u];
    out[1] = alpha[idx % 36u];
}

static void set_leaf(char dst[PUNIX_PATH_MAX + 1u], const char *dir, size_t len, char leaf) {
    memcpy(dst, dir, len);
    dst[len] = '/';
    dst[len + 1u] = leaf;
    dst[len + 2u] = '\0';
}

static bool make_stage_paths(stage_ctx_t *st, uint64_t tag) {
    size_t dlen = parent_len(st->path);
    if (dlen + PUNIX_STAGE_EXTRA > PUNIX_PATH_MAX) {
        return false;
    }
    if (dlen > 0u) {
        memcpy(st->dir, st->path, dlen);
    }
    st->dir[dlen] = '/';
    st->dir[dlen + 1u] = '.';
    fmt_b36_2(st->dir + dlen + 2u, tag);
    st->dir[dlen + 4u] = '\0';
    set_leaf(st->sock, st->dir, dlen + 4u, 's');
    set_leaf(st->old, st->dir, dlen + 4u, 'o');
    return true;
}

static uint64_t stage_seed(const punix_t *p, const stage_ctx_t *st, uint32_t seq) {
    uint64_t h = 0xcbf29ce484222325ULL ^ ((uint64_t)seq << 32) ^ (uint64_t)st->mode ^ (uint64_t)p->max_conn;
    for (size_t i = 0; st->path[i] != '\0'; i++) {
        h = (h ^ (uint64_t)(unsigned char)st->path[i]) * 0x100000001b3ULL;
    }
    return h;
}

static bool create_stage_dir(punix_t *p, stage_ctx_t *st) {
    uint32_t seq = p->stage_seq;
    p->stage_seq = seq + 1u;
    uint64_t seed = stage_seed(p, st, seq);
    for (uint32_t i = 0; i < PUNIX_STAGE_TRIES; i++) {
        if (!make_stage_paths(st, mix64(seed + i))) {
            return false;
        }
        int64_t r = p->sys->mkdir_priv(p->sys_ctx, st->dir);
        if (r == 0) {
            return true;
        }
        if (r != -(int64_t)EEXIST) {
            return false;
        }
    }
    return false;
}

static punix_rc_t fail_stage(punix_t *p, int f, const stage_ctx_t *st, bool has_sock) {
    (void)p->sys->close(p->sys_ctx, f);
    if (has_sock) {
        (void)p->sys->unlink(p->sys_ctx, st->sock);
    }
    (void)p->sys->rmdir(p->sys_ctx, st->dir);
    return PUNIX_NET;
}

static punix_rc_t classify_collision(punix_t *p, const char *path) {
    int64_t kind = p->sys->lstat_kind(p->sys_ctx, path);
    if (kind == PUNIX_KIND_OTHER) {
        return PUNIX_NOTSOCK;
    }
    return kind == PUNIX_KIND_SOCK ? PUNIX_INUSE : PUNIX_NET;
}

static punix_rc_t publish_stage(punix_t *p, int f, const stage_ctx_t *st) {
    int64_t rr = p->sys->rename(p->sys_ctx, st->sock, st->path);
    if (rr < 0) {
        (void)fail_stage(p, f, st, true);
        return rr == -(int64_t)EEXIST ? classify_collision(p, st->path) : PUNIX_NET;
    }
    (void)p->sys->rmdir(p->sys_ctx, st->dir);
    p->lfd = f;
    return PUNIX_OK;
}

static punix_rc_t bind_and_publish(punix_t *p, const stage_ctx_t *st) {
    int f = to_fd(p->sys->socket(p->sys_ctx));
    if (f < 0) {
        (void)p->sys->rmdir(p->sys_ctx, st->dir);
        return PUNIX_NET;
    }
    if (p->sys->bind(p->sys_ctx, f, st->sock) < 0) {
        return fail_stage(p, f, st, false);
    }
    if (p->sys->chmod(p->sys_ctx, st->sock, st->mode) < 0 || p->sys->listen(p->sys_ctx, f, PUNIX_BACKLOG) < 0) {
        return fail_stage(p, f, st, true);
    }
    return publish_stage(p, f, st);
}

punix_rc_t punix_listen(punix_t *p, const char *path, uint32_t mode) {
    if (p == NULL || p->lfd >= 0 || !valid_path(path) || (mode & ~0777u) != 0u) {
        return PUNIX_ARG;
    }
    bool need_move = false;
    punix_rc_t rc = precheck_existing(p, path, &need_move);
    if (rc != PUNIX_OK) {
        return rc;
    }
    stage_ctx_t st = {.path = path, .mode = mode};
    if (!create_stage_dir(p, &st)) {
        return PUNIX_NET;
    }
    rc = need_move ? move_and_judge(p, &st) : PUNIX_OK;
    return rc == PUNIX_OK ? bind_and_publish(p, &st) : rc;
}

punix_rc_t punix_accept(punix_t *p, uint32_t *conn) {
    if (p == NULL || conn == NULL || p->lfd < 0) {
        return PUNIX_ARG;
    }
    uint32_t slot = 0u;
    while (slot < p->max_conn && p->fd[slot] >= 0) {
        slot++;
    }
    if (slot == p->max_conn) {
        return PUNIX_AGAIN;
    }
    int64_t r = p->sys->accept(p->sys_ctx, p->lfd);
    if (r < 0) {
        return map_err(r);
    }
    p->fd[slot] = to_fd(r);
    *conn = slot;
    return PUNIX_OK;
}

punix_rc_t punix_recv(punix_t *p, uint32_t conn, punix_buf_t buf, size_t *n) {
    if (p == NULL || buf.ptr == NULL || n == NULL || buf.len == 0u || !punix_conn_open(p, conn)) {
        return PUNIX_ARG;
    }
    int64_t r = p->sys->recv(p->sys_ctx, p->fd[conn], buf.ptr, buf.len);
    if (r < 0) {
        return map_err(r);
    }
    *n = (size_t)r;
    return PUNIX_OK;
}

punix_rc_t punix_send(punix_t *p, uint32_t conn, punix_cbuf_t buf, size_t *n) {
    if (p == NULL || buf.ptr == NULL || n == NULL || buf.len == 0u || !punix_conn_open(p, conn)) {
        return PUNIX_ARG;
    }
    int64_t r = p->sys->send(p->sys_ctx, p->fd[conn], buf.ptr, buf.len);
    if (r < 0) {
        return map_err(r);
    }
    if (r == 0) {
        return PUNIX_AGAIN;
    }
    *n = (size_t)r;
    return PUNIX_OK;
}

punix_rc_t punix_wait(punix_t *p, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0) {
        return PUNIX_ARG;
    }
    size_t n = 0u;
    p->wait_fds[n] = p->lfd;
    n++;
    for (uint32_t i = 0; i < p->max_conn; i++) {
        if (p->fd[i] >= 0) {
            p->wait_fds[n] = p->fd[i];
            n++;
        }
    }
    int64_t r = p->sys->wait_readable(p->sys_ctx, p->wait_fds, n, timeout_ms);
    if (r < 0) {
        return r == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return r == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

static size_t watched_fds(punix_t *p, uint64_t watch) {
    size_t count = 0u;
    if ((watch & PUNIX_WATCH_LISTENER) != 0u) {
        p->wait_fds[count] = p->lfd;
        count++;
    }
    for (uint32_t slot = 0; slot < p->max_conn && slot < 63u; slot++) {
        if ((watch & ((uint64_t)1u << slot)) != 0u && p->fd[slot] >= 0) {
            p->wait_fds[count] = p->fd[slot];
            count++;
        }
    }
    return count;
}

punix_rc_t punix_wait_some(punix_t *p, uint64_t watch, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0) {
        return PUNIX_ARG;
    }
    size_t count = watched_fds(p, watch);
    int64_t ready = p->sys->wait_readable(p->sys_ctx, p->wait_fds, count, timeout_ms);
    if (ready < 0) {
        return ready == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return ready == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

punix_rc_t punix_wait_conn(punix_t *p, uint32_t conn, punix_want_t want, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0 || !punix_conn_open(p, conn) || (want != PUNIX_READABLE && want != PUNIX_WRITABLE)) {
        return PUNIX_ARG;
    }
    int64_t r = p->sys->wait_fd(p->sys_ctx, p->fd[conn], want == PUNIX_WRITABLE, timeout_ms);
    if (r < 0) {
        return r == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return r == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

punix_rc_t punix_close_conn(punix_t *p, uint32_t conn) {
    if (!punix_conn_open(p, conn)) {
        return PUNIX_ARG;
    }
    (void)p->sys->close(p->sys_ctx, p->fd[conn]);
    p->fd[conn] = -1;
    return PUNIX_OK;
}

punix_rc_t punix_close(punix_t *p) {
    if (!punix_is_listening(p)) {
        return PUNIX_ARG;
    }
    for (uint32_t i = 0; i < p->max_conn; i++) {
        if (p->fd[i] >= 0) {
            (void)p->sys->close(p->sys_ctx, p->fd[i]);
        }
    }
    (void)p->sys->close(p->sys_ctx, p->lfd);
    reset(p);
    return PUNIX_OK;
}
