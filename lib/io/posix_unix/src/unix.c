#include <errno.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/io/posix_unix/posix_unix.h"

enum { STAGE_TRIES = 256, STAGE_MODE = 0700, PERMISSION_BITS = 0777 };

enum {
    STAGE_TAG_AT = sizeof "/." - 1,
    STAGE_TAG_SIGNS = 2,
    STAGE_NAME_BYTES = STAGE_TAG_AT + STAGE_TAG_SIGNS,
    LEAF_BYTES = sizeof "/s" - 1
};

_Static_assert(STAGE_NAME_BYTES + LEAF_BYTES == PUNIX_STAGE_EXTRA, "what the stage adds to the folder of the path");

typedef struct stage_ctx_t {
    const char *path;
    uint32_t mode;
    char dir[PUNIX_PATH_MAX + 1u];
    char sock[PUNIX_PATH_MAX + 1u];
    char old[PUNIX_PATH_MAX + 1u];
} stage_ctx_t;

static int to_fd(int64_t val) {
    int32_t fd = -1;
    return val >= 0 && core_narrow_i32(val, &fd) ? fd : -1;
}

static bool fs_seam_a_ok(const punix_sys_t *sys) {
    return sys->socket != NULL && sys->bind != NULL && sys->listen != NULL && sys->connect != NULL;
}

static bool fs_seam_b_ok(const punix_sys_t *sys) {
    bool part_a = sys->lstat_kind != NULL && sys->mkdir_priv != NULL && sys->chmod != NULL && sys->rename != NULL;
    return part_a && sys->rename_move != NULL && sys->unlink != NULL && sys->rmdir != NULL;
}

static bool fs_seam_ok(const punix_sys_t *sys) {
    return fs_seam_a_ok(sys) && fs_seam_b_ok(sys);
}

static bool io_seam_ok(const punix_sys_t *sys) {
    bool part_a = sys->accept != NULL && sys->recv != NULL && sys->send != NULL;
    bool part_b = sys->close != NULL && sys->wait_readable != NULL && sys->wait_fd != NULL;
    return part_a && part_b;
}

static bool seam_complete(const punix_sys_t *sys) {
    return fs_seam_ok(sys) && io_seam_ok(sys);
}

static void reset(punix_t *listener) {
    listener->lfd = -1;
    for (uint32_t index = 0; index < listener->max_conn; index++) {
        listener->fd[index] = -1;
    }
}

bool punix_init(punix_t *listener, const punix_sys_t *sys, void *sys_ctx, punix_slots_t slots) {
    if (listener == NULL || sys == NULL || slots.fds == NULL || slots.wait_fds == NULL || slots.count == 0u ||
        slots.count > PUNIX_MAX_CONN) {
        return false;
    }
    if (!seam_complete(sys)) {
        return false;
    }
    listener->sys = sys;
    listener->sys_ctx = sys_ctx;
    listener->fd = slots.fds;
    listener->wait_fds = slots.wait_fds;
    listener->max_conn = slots.count;
    listener->stage_seq = 0u;
    reset(listener);
    return true;
}

bool punix_init_real(punix_t *listener, punix_slots_t slots) {
    return punix_init(listener, &punix_sys_libc, NULL, slots);
}

bool punix_is_listening(const punix_t *listener) {
    return listener != NULL && listener->lfd >= 0;
}

bool punix_conn_open(const punix_t *listener, uint32_t conn) {
    return listener != NULL && listener->fd != NULL && conn < listener->max_conn && listener->fd[conn] >= 0;
}

uint32_t punix_max_conn(const punix_t *listener) {
    return listener == NULL ? 0u : listener->max_conn;
}

static punix_rc_t map_err(int64_t err) {
    return (err == -(int64_t)EAGAIN || err == -(int64_t)EINTR) ? PUNIX_AGAIN : PUNIX_NET;
}

static size_t parent_len(const char *path) {
    const char *slash = strrchr(path, '/');
    return (slash == NULL || slash == path) ? 0u : (size_t)(slash - path);
}

static const char *target_base(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash == NULL ? path : slash + 1;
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

static punix_rc_t probe_path(punix_t *listener, const char *path, bool *gone) {
    int probe_fd = to_fd(listener->sys->socket(listener->sys_ctx));
    if (probe_fd < 0) {
        return PUNIX_NET;
    }
    int64_t conn_res = listener->sys->connect(listener->sys_ctx, probe_fd, path);
    (void)listener->sys->close(listener->sys_ctx, probe_fd);
    if (conn_res == 0 || conn_res == -(int64_t)EAGAIN || conn_res == -(int64_t)EINPROGRESS) {
        return PUNIX_INUSE;
    }
    if (conn_res == -(int64_t)ECONNREFUSED) {
        return PUNIX_OK;
    }
    if (gone != NULL && conn_res == -(int64_t)ENOENT) {
        *gone = true;
        return PUNIX_OK;
    }
    return PUNIX_NET;
}

static punix_rc_t precheck_existing(punix_t *listener, const char *path, bool *need_move) {
    *need_move = false;
    int64_t kind = listener->sys->lstat_kind(listener->sys_ctx, path);
    if (kind == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (kind == PUNIX_KIND_OTHER) {
        return PUNIX_NOTSOCK;
    }
    if (kind != PUNIX_KIND_SOCK) {
        return PUNIX_NET;
    }
    bool gone = false;
    punix_rc_t result = probe_path(listener, path, &gone);
    if (result == PUNIX_OK && !gone) {
        *need_move = true;
    }
    return result;
}

static punix_rc_t restore_old(punix_t *listener, const stage_ctx_t *stage, punix_rc_t wanted) {
    if (listener->sys->rename(listener->sys_ctx, stage->old, stage->path) == 0) {
        (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
        return wanted;
    }
    int64_t kind = listener->sys->lstat_kind(listener->sys_ctx, stage->path);
    if (kind == -(int64_t)ENOENT &&
        listener->sys->rename_move(listener->sys_ctx, stage->old, stage->path) == 0) {
        (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
        return wanted;
    }
    return PUNIX_NET;
}

static punix_rc_t probe_and_unlink_old(punix_t *listener, const stage_ctx_t *stage) {
    bool gone = false;
    punix_rc_t result = probe_path(listener, stage->old, &gone);
    if (gone) {
        return PUNIX_OK;
    }
    if (result != PUNIX_OK) {
        return restore_old(listener, stage, result);
    }
    int64_t unlink_res = listener->sys->unlink(listener->sys_ctx, stage->old);
    return (unlink_res < 0 && unlink_res != -(int64_t)ENOENT) ? PUNIX_NET : PUNIX_OK;
}

static punix_rc_t judge_old(punix_t *listener, const stage_ctx_t *stage) {
    int64_t kind = listener->sys->lstat_kind(listener->sys_ctx, stage->old);
    if (kind == PUNIX_KIND_OTHER) {
        return restore_old(listener, stage, PUNIX_NOTSOCK);
    }
    if (kind == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (kind != PUNIX_KIND_SOCK) {
        return restore_old(listener, stage, PUNIX_NET);
    }
    return probe_and_unlink_old(listener, stage);
}

static punix_rc_t move_and_judge(punix_t *listener, const stage_ctx_t *stage) {
    int64_t move_res = listener->sys->rename_move(listener->sys_ctx, stage->path, stage->old);
    if (move_res == -(int64_t)ENOENT) {
        return PUNIX_OK;
    }
    if (move_res < 0) {
        (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
        return PUNIX_NET;
    }
    return judge_old(listener, stage);
}

static uint64_t mix64(uint64_t val) {
    enum { FIRST_SHIFT = 30, SECOND_SHIFT = 27, LAST_SHIFT = 31 };
    static const uint64_t golden_step = 0x9e3779b97f4a7c15ULL;
    static const uint64_t first_factor = 0xbf58476d1ce4e5b9ULL, second_factor = 0x94d049bb133111ebULL;
    val += golden_step;
    val = (val ^ (val >> FIRST_SHIFT)) * first_factor;
    val = (val ^ (val >> SECOND_SHIFT)) * second_factor;
    return val ^ (val >> LAST_SHIFT);
}

static void fmt_tag(char out[STAGE_TAG_SIGNS], uint64_t val) {
    static const char alpha[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    enum { BASE = sizeof alpha - 1 };
    uint64_t idx = val % (BASE * BASE);
    out[0] = alpha[(idx / BASE) % BASE];
    out[1] = alpha[idx % BASE];
}

static void set_leaf(char dst[PUNIX_PATH_MAX + 1u], const char *dir, size_t len, char leaf) {
    memcpy(dst, dir, len);
    dst[len] = '/';
    dst[len + 1u] = leaf;
    dst[len + LEAF_BYTES] = '\0';
}

static bool make_stage_paths(stage_ctx_t *stage, uint64_t tag, size_t *dir_len_out) {
    size_t dlen = parent_len(stage->path);
    if (dlen + PUNIX_STAGE_EXTRA > PUNIX_PATH_MAX) {
        return false;
    }
    if (dlen > 0u) {
        memcpy(stage->dir, stage->path, dlen);
    }
    stage->dir[dlen] = '/';
    stage->dir[dlen + 1u] = '.';
    fmt_tag(stage->dir + dlen + STAGE_TAG_AT, tag);
    stage->dir[dlen + STAGE_NAME_BYTES] = '\0';
    set_leaf(stage->sock, stage->dir, dlen + STAGE_NAME_BYTES, 's');
    set_leaf(stage->old, stage->dir, dlen + STAGE_NAME_BYTES, 'o');
    *dir_len_out = dlen;
    return true;
}

static uint64_t stage_seed(const punix_t *listener, const stage_ctx_t *stage, uint32_t seq) {
    static const uint64_t fnv_offset_basis = 0xcbf29ce484222325ULL;
    static const uint64_t fnv_prime = 0x100000001b3ULL;
    uint64_t hash = fnv_offset_basis ^ ((uint64_t)seq << CORE_BITS_OF_32) ^ (uint64_t)stage->mode ^
                    (uint64_t)listener->max_conn;
    for (size_t index = 0; stage->path[index] != '\0'; index++) {
        hash = (hash ^ (uint64_t)(unsigned char)stage->path[index]) * fnv_prime;
    }
    return hash;
}

static int mkdir_stage_once(punix_t *listener, const char *dir) {
    int64_t mk_res = listener->sys->mkdir_priv(listener->sys_ctx, dir);
    if (mk_res == 0) {
        if (listener->sys->chmod(listener->sys_ctx, dir, STAGE_MODE) < 0) {
            (void)listener->sys->rmdir(listener->sys_ctx, dir);
            return -1;
        }
        return 0;
    }
    return mk_res == -(int64_t)EEXIST ? 1 : -1;
}

static int try_stage_dir(punix_t *listener, stage_ctx_t *stage, const char *base, uint64_t tag) {
    size_t dlen = 0u;
    if (!make_stage_paths(stage, tag, &dlen)) {
        return -1;
    }
    if (strcmp(stage->dir + dlen + 1u, base) == 0) {
        return 1;
    }
    int status = mkdir_stage_once(listener, stage->dir);
    if (status != 1) {
        return status;
    }
    if (listener->sys->rmdir(listener->sys_ctx, stage->dir) != 0) {
        return 1;
    }
    return mkdir_stage_once(listener, stage->dir);
}

static bool create_stage_dir(punix_t *listener, stage_ctx_t *stage) {
    uint32_t seq = listener->stage_seq;
    listener->stage_seq = seq + 1u;
    uint64_t seed = stage_seed(listener, stage, seq);
    const char *base = target_base(stage->path);
    for (uint32_t attempt = 0; attempt < STAGE_TRIES; attempt++) {
        int status = try_stage_dir(listener, stage, base, mix64(seed + attempt));
        if (status <= 0) {
            return status == 0;
        }
    }
    return false;
}

static void drop_stage(punix_t *listener, int sock_fd, const stage_ctx_t *stage, bool has_sock) {
    (void)listener->sys->close(listener->sys_ctx, sock_fd);
    if (has_sock) {
        (void)listener->sys->unlink(listener->sys_ctx, stage->sock);
    }
    (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
}

static punix_rc_t classify_collision(punix_t *listener, const char *path) {
    int64_t kind = listener->sys->lstat_kind(listener->sys_ctx, path);
    if (kind == PUNIX_KIND_OTHER) {
        return PUNIX_NOTSOCK;
    }
    return kind == PUNIX_KIND_SOCK ? PUNIX_INUSE : PUNIX_NET;
}

static punix_rc_t publish_stage(punix_t *listener, int sock_fd, const stage_ctx_t *stage) {
    int64_t ren_res = listener->sys->rename(listener->sys_ctx, stage->sock, stage->path);
    if (ren_res < 0) {
        drop_stage(listener, sock_fd, stage, true);
        return ren_res == -(int64_t)EEXIST ? classify_collision(listener, stage->path) : PUNIX_NET;
    }
    (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
    listener->lfd = sock_fd;
    return PUNIX_OK;
}

static punix_rc_t bind_and_publish(punix_t *listener, const stage_ctx_t *stage) {
    int sock_fd = to_fd(listener->sys->socket(listener->sys_ctx));
    if (sock_fd < 0) {
        (void)listener->sys->rmdir(listener->sys_ctx, stage->dir);
        return PUNIX_NET;
    }
    if (listener->sys->bind(listener->sys_ctx, sock_fd, stage->sock) < 0) {
        drop_stage(listener, sock_fd, stage, false);
        return PUNIX_NET;
    }
    if (listener->sys->chmod(listener->sys_ctx, stage->sock, stage->mode) < 0 ||
        listener->sys->listen(listener->sys_ctx, sock_fd, PUNIX_BACKLOG) < 0) {
        drop_stage(listener, sock_fd, stage, true);
        return PUNIX_NET;
    }
    return publish_stage(listener, sock_fd, stage);
}

punix_rc_t punix_listen(punix_t *listener, const char *path, uint32_t mode) {
    if (listener == NULL || listener->lfd >= 0 || !valid_path(path) || (mode & ~(uint32_t)PERMISSION_BITS) != 0u) {
        return PUNIX_ARG;
    }
    bool need_move = false;
    punix_rc_t result = precheck_existing(listener, path, &need_move);
    if (result != PUNIX_OK) {
        return result;
    }
    stage_ctx_t stage = {.path = path, .mode = mode};
    if (!create_stage_dir(listener, &stage)) {
        return PUNIX_NET;
    }
    result = need_move ? move_and_judge(listener, &stage) : PUNIX_OK;
    return result == PUNIX_OK ? bind_and_publish(listener, &stage) : result;
}

punix_rc_t punix_accept(punix_t *listener, uint32_t *conn) {
    if (listener == NULL || conn == NULL || listener->lfd < 0) {
        return PUNIX_ARG;
    }
    uint32_t slot = 0u;
    while (slot < listener->max_conn && listener->fd[slot] >= 0) {
        slot++;
    }
    if (slot == listener->max_conn) {
        return PUNIX_AGAIN;
    }
    int64_t accepted = listener->sys->accept(listener->sys_ctx, listener->lfd);
    if (accepted < 0) {
        return map_err(accepted);
    }
    listener->fd[slot] = to_fd(accepted);
    *conn = slot;
    return PUNIX_OK;
}

punix_rc_t punix_recv(punix_t *listener, uint32_t conn, punix_buf_t buf, size_t *out_len) {
    if (listener == NULL || buf.ptr == NULL || out_len == NULL || buf.len == 0u || !punix_conn_open(listener, conn)) {
        return PUNIX_ARG;
    }
    int64_t got = listener->sys->recv(listener->sys_ctx, listener->fd[conn], buf.ptr, buf.len);
    if (got < 0) {
        return map_err(got);
    }
    *out_len = (size_t)got;
    return PUNIX_OK;
}

punix_rc_t punix_send(punix_t *listener, uint32_t conn, punix_cbuf_t buf, size_t *out_len) {
    if (listener == NULL || buf.ptr == NULL || out_len == NULL || buf.len == 0u || !punix_conn_open(listener, conn)) {
        return PUNIX_ARG;
    }
    int64_t put = listener->sys->send(listener->sys_ctx, listener->fd[conn], buf.ptr, buf.len);
    if (put < 0) {
        return map_err(put);
    }
    if (put == 0) {
        return PUNIX_AGAIN;
    }
    *out_len = (size_t)put;
    return PUNIX_OK;
}

punix_rc_t punix_wait(punix_t *listener, uint32_t timeout_ms) {
    if (listener == NULL || listener->lfd < 0) {
        return PUNIX_ARG;
    }
    size_t count = 0u;
    listener->wait_fds[count] = listener->lfd;
    count++;
    for (uint32_t index = 0; index < listener->max_conn; index++) {
        if (listener->fd[index] >= 0) {
            listener->wait_fds[count] = listener->fd[index];
            count++;
        }
    }
    int64_t ready = listener->sys->wait_readable(listener->sys_ctx, listener->wait_fds, count, timeout_ms);
    if (ready < 0) {
        return ready == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return ready == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

static size_t watched_fds(punix_t *listener, uint64_t watch) {
    size_t count = 0u;
    if ((watch & PUNIX_WATCH_LISTENER) != 0u) {
        listener->wait_fds[count] = listener->lfd;
        count++;
    }
    for (uint32_t slot = 0; slot < listener->max_conn && slot < PUNIX_WATCH_LISTENER_BIT; slot++) {
        if ((watch & ((uint64_t)1u << slot)) != 0u && listener->fd[slot] >= 0) {
            listener->wait_fds[count] = listener->fd[slot];
            count++;
        }
    }
    return count;
}

punix_rc_t punix_wait_some(punix_t *listener, uint64_t watch, uint32_t timeout_ms) {
    if (listener == NULL || listener->lfd < 0) {
        return PUNIX_ARG;
    }
    size_t count = watched_fds(listener, watch);
    int64_t ready = listener->sys->wait_readable(listener->sys_ctx, listener->wait_fds, count, timeout_ms);
    if (ready < 0) {
        return ready == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return ready == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

punix_rc_t punix_wait_conn(punix_t *listener, uint32_t conn, punix_want_t want, uint32_t timeout_ms) {
    if (listener == NULL || listener->lfd < 0 || !punix_conn_open(listener, conn) ||
        (want != PUNIX_READABLE && want != PUNIX_WRITABLE)) {
        return PUNIX_ARG;
    }
    int64_t ready = listener->sys->wait_fd(listener->sys_ctx, listener->fd[conn], want == PUNIX_WRITABLE, timeout_ms);
    if (ready < 0) {
        return ready == -(int64_t)EINTR ? PUNIX_AGAIN : PUNIX_NET;
    }
    return ready == 0 ? PUNIX_AGAIN : PUNIX_OK;
}

void punix_drop_conn(punix_t *listener, uint32_t conn) {
    if (!punix_conn_open(listener, conn)) {
        return;
    }
    (void)listener->sys->close(listener->sys_ctx, listener->fd[conn]);
    listener->fd[conn] = -1;
}

punix_rc_t punix_close_conn(punix_t *listener, uint32_t conn) {
    if (!punix_conn_open(listener, conn)) {
        return PUNIX_ARG;
    }
    punix_drop_conn(listener, conn);
    return PUNIX_OK;
}

punix_rc_t punix_close(punix_t *listener) {
    if (!punix_is_listening(listener)) {
        return PUNIX_ARG;
    }
    for (uint32_t index = 0; index < listener->max_conn; index++) {
        if (listener->fd[index] >= 0) {
            (void)listener->sys->close(listener->sys_ctx, listener->fd[index]);
        }
    }
    (void)listener->sys->close(listener->sys_ctx, listener->lfd);
    reset(listener);
    return PUNIX_OK;
}
