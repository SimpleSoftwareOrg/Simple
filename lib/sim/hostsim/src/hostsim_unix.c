/* Simulated Unix-domain socket listener twin over punix_sys_t (see hostsim_unix.h). */
#include <errno.h>
#include <limits.h>
#include <string.h>

#include "lib/sim/hostsim/hostsim_unix.h"

typedef struct unix_watchset {
    const int *handles;
    size_t count;
    bool write;
} unix_watchset;

static void copy_str(char dst[PUNIX_PATH_MAX + 1u], const char *src) {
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

enum { OLD_NONE = 0, OLD_STALE_SOCK = 1, OLD_LIVE_SOCK = 2, OLD_OTHER = 3 };

static simclock_t *active_clock(hostsim_unix *u) { return u->clock_ptr != NULL ? u->clock_ptr : &u->clock; }
static uint64_t now_ms(const hostsim_unix *u) { return (u->clock_ptr != NULL ? u->clock_ptr : &u->clock)->mono_ms; }

static void refuse_unheard(hostsim_unix *u, uint64_t now) {
    if (u->listening) {
        return;
    }
    for (uint32_t i = 0; i < u->client_count; i++) {
        hostsim_unix_client *c = &u->clients[i];
        if (!c->accepted && !c->refused && c->arrive_ms <= now) {
            c->refused = true;
        }
    }
}

static hostsim_unix_client *client_of_fd(hostsim_unix *u, int handle) {
    if (handle < HOSTSIM_UNIX_FIRST_HANDLE) {
        return NULL;
    }
    uint32_t idx = (uint32_t)(handle - HOSTSIM_UNIX_FIRST_HANDLE);
    return idx < u->client_count ? &u->clients[idx] : NULL;
}

static uint32_t available(const hostsim_unix_client *c, uint64_t now) {
    uint32_t end = 0;
    for (uint32_t i = 0; i < c->chunk_count; i++) {
        if (c->chunks[i].at_ms <= now && c->chunks[i].end > end) {
            end = c->chunks[i].end;
        }
    }
    return end;
}

static bool ended(const hostsim_unix_client *c, uint64_t now) { return c->end_ms <= now && c->taken == c->request_len; }
static bool broken(const hostsim_unix_client *c, uint64_t now) { return c->reset_ms <= now; }
static bool waiting_at(const hostsim_unix_client *c, uint64_t now) { return !c->accepted && !c->refused && c->arrive_ms <= now; }

static hostsim_unix_client *next_waiting(hostsim_unix *u, uint64_t now) {
    hostsim_unix_client *found = NULL;
    for (uint32_t i = 0; i < u->client_count; i++) {
        hostsim_unix_client *c = &u->clients[i];
        if (!waiting_at(c, now)) {
            continue;
        }
        if (found == NULL || c->arrive_ms < found->arrive_ms) {
            found = c;
        }
    }
    return found;
}

static bool is_listener(const hostsim_unix *u, int fd) { return u->listening && u->listener_handle >= 0 && fd == u->listener_handle; }
static bool is_sock_handle(const hostsim_unix *u, int fd) { return fd >= HOSTSIM_UNIX_FIRST_SOCK_HANDLE && fd < u->next_sock_handle; }
static int64_t u_socket(void *ctx) {
    hostsim_unix *u = ctx;
    if (u->next_sock_handle >= INT_MAX) {
        return -(int64_t)EMFILE;
    }
    int64_t fd = (int64_t)u->next_sock_handle;
    u->next_sock_handle++;
    return fd;
}

static int64_t u_lstat(void *ctx, const char *path) {
    const hostsim_unix *u = ctx;
    if (u->old_staged && path != NULL && strcmp(path, u->stage_old) == 0) {
        return u->old_kind == OLD_OTHER ? PUNIX_KIND_OTHER : PUNIX_KIND_SOCK;
    }
    if (u->not_socket) {
        return PUNIX_KIND_OTHER;
    }
    return (u->live_elsewhere || u->stale_socket || u->bound) ? PUNIX_KIND_SOCK : -(int64_t)ENOENT;
}

static int64_t u_connect(void *ctx, int fd, const char *path) {
    const hostsim_unix *u = ctx;
    (void)fd;
    if (u->old_staged && path != NULL && strcmp(path, u->stage_old) == 0) {
        return u->old_kind == OLD_LIVE_SOCK ? 0 : -(int64_t)ECONNREFUSED;
    }
    return (u->live_elsewhere || u->listening) ? 0 : -(int64_t)ECONNREFUSED;
}

static int64_t u_mkdir(void *ctx, const char *path) {
    hostsim_unix *u = ctx;
    if (u->stage_exists) {
        return -(int64_t)EEXIST;
    }
    copy_str(u->stage_dir, path);
    u->stage_exists = true;
    return 0;
}

static int64_t u_bind(void *ctx, int fd, const char *path) {
    hostsim_unix *u = ctx;
    (void)fd;
    copy_str(u->stage_sock, path);
    u->sock_staged = true;
    return 0;
}

static int64_t u_chmod(void *ctx, const char *path, uint32_t mode) {
    hostsim_unix *u = ctx;
    (void)path;
    u->stage_mode = mode;
    return 0;
}

static int64_t u_listen(void *ctx, int fd, int backlog) {
    hostsim_unix *u = ctx;
    (void)backlog;
    if (!is_sock_handle(u, fd)) {
        return -(int64_t)EBADF;
    }
    refuse_unheard(u, now_ms(u));
    u->listener_handle = fd;
    u->listening = true;
    return 0;
}

static int64_t u_rename(void *ctx, const char *old_path, const char *new_path) {
    hostsim_unix *u = ctx;
    if (u->not_socket || u->live_elsewhere || u->stale_socket || u->bound) {
        return -(int64_t)EEXIST;
    }
    if (u->old_staged && strcmp(old_path, u->stage_old) == 0) {
        u->stale_socket = (u->old_kind == OLD_STALE_SOCK);
        u->live_elsewhere = (u->old_kind == OLD_LIVE_SOCK);
        u->not_socket = (u->old_kind == OLD_OTHER);
        u->old_staged = false;
        u->old_kind = OLD_NONE;
        return 0;
    }
    copy_str(u->path, new_path);
    u->mode = u->stage_mode;
    u->bound = true;
    u->sock_staged = false;
    return 0;
}

static uint8_t take_target(hostsim_unix *u) {
    if (u->not_socket) {
        u->not_socket = false;
        return OLD_OTHER;
    }
    if (u->live_elsewhere) {
        u->live_elsewhere = false;
        return OLD_LIVE_SOCK;
    }
    if (u->stale_socket) {
        u->stale_socket = false;
        u->bound = false;
        return OLD_STALE_SOCK;
    }
    if (u->bound) {
        u->bound = false;
        return OLD_LIVE_SOCK;
    }
    return OLD_NONE;
}

static int64_t u_rename_move(void *ctx, const char *old_path, const char *new_path) {
    hostsim_unix *u = ctx;
    (void)old_path;
    uint8_t kind = take_target(u);
    if (kind == OLD_NONE) {
        return -(int64_t)ENOENT;
    }
    u->old_kind = kind;
    copy_str(u->stage_old, new_path);
    u->old_staged = true;
    return 0;
}

static int64_t u_unlink(void *ctx, const char *path) {
    hostsim_unix *u = ctx;
    if (u->old_staged && strcmp(u->stage_old, path) == 0) {
        u->old_staged = false;
        u->old_kind = OLD_NONE;
        return 0;
    }
    if (u->sock_staged && strcmp(u->stage_sock, path) == 0) {
        u->sock_staged = false;
        return 0;
    }
    return -(int64_t)ENOENT;
}

static int64_t u_rmdir(void *ctx, const char *path) {
    hostsim_unix *u = ctx;
    (void)path;
    u->stage_exists = false;
    return 0;
}

static int64_t u_accept(void *ctx, int fd) {
    hostsim_unix *u = ctx;
    uint64_t now = now_ms(u);
    if (!is_listener(u, fd)) {
        refuse_unheard(u, now);
        return -(int64_t)EAGAIN;
    }
    hostsim_unix_client *c = next_waiting(u, now);
    if (c == NULL) {
        return -(int64_t)EAGAIN;
    }
    c->accepted = true;
    c->accepted_ms = now;
    u->moves++;
    return HOSTSIM_UNIX_FIRST_HANDLE + (int64_t)(c - u->clients);
}

static uint32_t clamp_u32(size_t v, uint32_t limit) {
    if (v >= (size_t)limit) {
        return limit;
    }
    uint32_t out = 0u;
    size_t rem = v;
    for (uint32_t bit = 0x80000000u; bit != 0u; bit >>= 1) {
        if (rem >= (size_t)bit) {
            rem -= (size_t)bit;
            out |= bit;
        }
    }
    return out;
}

static int64_t u_recv(void *ctx, int fd, void *buf, size_t cap) {
    hostsim_unix *u = ctx;
    hostsim_unix_client *c = client_of_fd(u, fd);
    uint64_t now = now_ms(u);
    if (c == NULL || c->closed) {
        return -(int64_t)EBADF;
    }
    uint32_t give = available(c, now) - c->taken;
    if (give == 0u && !broken(c, now) && !ended(c, now)) {
        return -(int64_t)EAGAIN;
    }
    u->moves++;
    if (give == 0u) {
        return broken(c, now) ? -(int64_t)ECONNRESET : 0;
    }
    give = clamp_u32(cap, give);
    memcpy(buf, c->request + c->taken, give);
    c->taken += give;
    return (int64_t)give;
}

static int64_t u_send(void *ctx, int fd, const void *buf, size_t len) {
    hostsim_unix *u = ctx;
    hostsim_unix_client *c = client_of_fd(u, fd);
    if (c == NULL || c->closed) {
        return -(int64_t)EBADF;
    }
    if (broken(c, now_ms(u))) {
        return -(int64_t)EPIPE;
    }
    uint32_t room = HOSTSIM_UNIX_ANS_BYTES - c->answer_len;
    if (room == 0u) {
        return -(int64_t)EAGAIN;
    }
    uint32_t put = clamp_u32(len, room);
    memcpy(c->answer + c->answer_len, buf, put);
    c->answer_len += put;
    u->moves++;
    return (int64_t)put;
}

static void close_listener(hostsim_unix *u, uint64_t now) {
    u->listening = false;
    u->listener_handle = -1;
    if (u->bound && !u->live_elsewhere && !u->not_socket) {
        u->stale_socket = true;
    }
    refuse_unheard(u, now);
}

static int64_t u_close(void *ctx, int fd) {
    hostsim_unix *u = ctx;
    hostsim_unix_client *c = client_of_fd(u, fd);
    uint64_t now = now_ms(u);
    u->moves++;
    if (is_listener(u, fd)) {
        close_listener(u, now);
        return 0;
    }
    if (c != NULL) {
        c->closed = true;
        c->closes++;
        c->closed_ms = now;
        return 0;
    }
    return is_sock_handle(u, fd) ? 0 : -(int64_t)EBADF;
}

static bool handle_ready(hostsim_unix *u, int fd, bool write) {
    hostsim_unix_client *c = client_of_fd(u, fd);
    uint64_t now = now_ms(u);
    if (is_listener(u, fd)) {
        return next_waiting(u, now) != NULL;
    }
    if (c == NULL || c->closed) {
        return true;
    }
    if (write) {
        return broken(c, now) || c->answer_len < HOSTSIM_UNIX_ANS_BYTES;
    }
    return broken(c, now) || c->taken < available(c, now) || ended(c, now);
}

static uint64_t sooner(uint64_t moment, uint64_t now, uint64_t next) { return (moment > now && moment < next) ? moment : next; }
static uint64_t listener_due(const hostsim_unix *u, uint64_t now, uint64_t next) {
    for (uint32_t j = 0; j < u->client_count; j++) {
        if (!u->clients[j].accepted && !u->clients[j].refused) {
            next = sooner(u->clients[j].arrive_ms, now, next);
        }
    }
    return next;
}

static uint64_t client_due(const hostsim_unix_client *c, bool write, uint64_t now, uint64_t next) {
    if (!c->accepted || c->closed) {
        return next;
    }
    next = sooner(c->reset_ms, now, next);
    if (write) {
        return next;
    }
    next = sooner(c->end_ms, now, next);
    for (uint32_t k = 0; k < c->chunk_count; k++) {
        next = sooner(c->chunks[k].at_ms, now, next);
    }
    return next;
}

static uint64_t next_due(const hostsim_unix *u, const unix_watchset *set, uint64_t now) {
    uint64_t next = UINT64_MAX;
    for (size_t i = 0; i < set->count; i++) {
        int fd = set->handles[i];
        if (is_listener(u, fd)) {
            next = listener_due(u, now, next);
        } else if (fd >= HOSTSIM_UNIX_FIRST_HANDLE) {
            uint32_t idx = (uint32_t)(fd - HOSTSIM_UNIX_FIRST_HANDLE);
            if (idx < u->client_count) {
                next = client_due(&u->clients[idx], set->write, now, next);
            }
        }
    }
    return next;
}

static int64_t wait_on(hostsim_unix *u, const unix_watchset *set, uint32_t timeout_ms) {
    uint64_t began = now_ms(u);
    uint32_t ready = 0u;
    for (size_t i = 0; i < set->count; i++) {
        ready += handle_ready(u, set->handles[i], set->write) ? 1u : 0u;
    }
    if (ready == 0u) {
        uint64_t next = next_due(u, set, began);
        uint64_t step = (next != UINT64_MAX && next - began <= timeout_ms) ? (next - began) : timeout_ms;
        simclock_advance(active_clock(u), step);
        refuse_unheard(u, now_ms(u));
        for (size_t i = 0; i < set->count; i++) {
            ready += handle_ready(u, set->handles[i], set->write) ? 1u : 0u;
        }
    }
    return (int64_t)ready;
}

static int64_t u_wait_readable(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    unix_watchset set = {.handles = fds, .count = n, .write = false};
    return wait_on(ctx, &set, timeout_ms);
}
static int64_t u_wait_fd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    unix_watchset set = {.handles = &fd, .count = 1, .write = want_write};
    return wait_on(ctx, &set, timeout_ms) > 0 ? 1 : 0;
}
static const punix_sys_t UNIX_TABLE = {u_socket, u_bind,        u_listen, u_connect, u_lstat,  u_mkdir,
                                       u_chmod,  u_rename,      u_rename_move, u_unlink, u_rmdir, u_accept,
                                       u_recv,   u_send,        u_close,  u_wait_readable, u_wait_fd};
const punix_sys_t *hostsim_unix_table(void) { return &UNIX_TABLE; }
static void reset_unix(hostsim_unix *u) {
    memset(u, 0, sizeof *u);
    u->listener_handle = -1;
    u->next_sock_handle = HOSTSIM_UNIX_FIRST_SOCK_HANDLE;
}
void hostsim_unix_init(hostsim_unix *u, uint64_t start_ms) {
    reset_unix(u);
    simclock_init(&u->clock, start_ms);
    u->clock_ptr = &u->clock;
}
void hostsim_unix_init_clock(hostsim_unix *u, simclock_t *clock) {
    reset_unix(u);
    if (clock != NULL) {
        u->clock_ptr = clock;
    } else {
        simclock_init(&u->clock, 0u);
        u->clock_ptr = &u->clock;
    }
}
uint64_t hostsim_unix_now(const hostsim_unix *u) { return now_ms(u); }
void hostsim_unix_advance(hostsim_unix *u, uint64_t millis) {
    simclock_advance(active_clock(u), millis);
    refuse_unheard(u, now_ms(u));
}

static hostsim_unix_client *client_at(hostsim_unix *u, uint32_t client) {
    return (u == NULL || client == 0u || client > u->client_count) ? NULL : &u->clients[client - 1u];
}

static bool add_chunk(hostsim_unix_client *c, uint64_t at_ms, const void *bytes, uint32_t len) {
    if (c->chunk_count >= HOSTSIM_UNIX_CHUNKS || len > HOSTSIM_UNIX_REQ_BYTES - c->request_len) {
        return false;
    }
    if (len > 0u) {
        memcpy(c->request + c->request_len, bytes, len);
    }
    c->request_len += len;
    c->chunks[c->chunk_count] = (hostsim_unix_chunk){.at_ms = at_ms, .end = c->request_len};
    c->chunk_count++;
    return true;
}

uint32_t hostsim_unix_client_at(hostsim_unix *u, uint64_t at_ms, const void *bytes, uint32_t len) {
    if (u == NULL || u->client_count >= HOSTSIM_UNIX_CLIENTS || len > HOSTSIM_UNIX_REQ_BYTES ||
        (bytes == NULL && len > 0u)) {
        return 0u;
    }
    hostsim_unix_client *c = &u->clients[u->client_count++];
    memset(c, 0, offsetof(hostsim_unix_client, request));
    c->arrive_ms = at_ms;
    c->end_ms = UINT64_MAX;
    c->reset_ms = UINT64_MAX;
    c->refused = (!u->listening && at_ms <= now_ms(u));
    (void)add_chunk(c, at_ms, bytes, len);
    return u->client_count;
}

bool hostsim_unix_client_more(hostsim_unix *u, uint32_t client, uint64_t at_ms, hostsim_unix_span data) {
    hostsim_unix_client *c = client_at(u, client);
    if (c == NULL || (data.ptr == NULL && data.len > 0u)) {
        return false;
    }
    return add_chunk(c, at_ms, data.ptr, data.len);
}

bool hostsim_unix_client_end(hostsim_unix *u, uint32_t client, uint64_t at_ms) {
    hostsim_unix_client *c = client_at(u, client);
    if (c == NULL) {
        return false;
    }
    c->end_ms = at_ms;
    return true;
}

bool hostsim_unix_client_reset(hostsim_unix *u, uint32_t client, uint64_t at_ms) {
    hostsim_unix_client *c = client_at(u, client);
    if (c == NULL) {
        return false;
    }
    c->reset_ms = at_ms;
    return true;
}

const hostsim_unix_client *hostsim_unix_client_of(const hostsim_unix *u, uint32_t client) {
    return (u == NULL || client == 0u || client > u->client_count) ? NULL : &u->clients[client - 1u];
}

bool hostsim_unix_settled(const hostsim_unix *u, uint32_t client) {
    const hostsim_unix_client *c = hostsim_unix_client_of(u, client);
    return c != NULL && (c->closed || c->refused);
}
