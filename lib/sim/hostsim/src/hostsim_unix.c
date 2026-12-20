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
    size_t len = strlen(src);
    if (len > PUNIX_PATH_MAX) {
        len = PUNIX_PATH_MAX;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

enum { OLD_NONE = 0, OLD_STALE_SOCK = 1, OLD_LIVE_SOCK = 2, OLD_OTHER = 3 };

static simclock_t *active_clock(hostsim_unix *sim) { return sim->clock_ptr != NULL ? sim->clock_ptr : &sim->clock; }
static uint64_t now_ms(const hostsim_unix *sim) { return (sim->clock_ptr != NULL ? sim->clock_ptr : &sim->clock)->mono_ms; }

static void refuse_unheard(hostsim_unix *sim, uint64_t now) {
    if (sim->listening) {
        return;
    }
    for (uint32_t index = 0; index < sim->client_count; index++) {
        hostsim_unix_client *cli = &sim->clients[index];
        if (!cli->accepted && !cli->refused && cli->arrive_ms <= now) {
            cli->refused = true;
        }
    }
}

static hostsim_unix_client *client_of_fd(hostsim_unix *sim, int handle) {
    if (handle < HOSTSIM_UNIX_FIRST_HANDLE) {
        return NULL;
    }
    uint32_t idx = (uint32_t)(handle - HOSTSIM_UNIX_FIRST_HANDLE);
    return idx < sim->client_count ? &sim->clients[idx] : NULL;
}

static uint32_t available(const hostsim_unix_client *cli, uint64_t now) {
    uint32_t end = 0;
    for (uint32_t index = 0; index < cli->chunk_count; index++) {
        if (cli->chunks[index].at_ms <= now && cli->chunks[index].end > end) {
            end = cli->chunks[index].end;
        }
    }
    return end;
}

static bool ended(const hostsim_unix_client *cli, uint64_t now) { return cli->end_ms <= now && cli->taken == cli->request_len; }
static bool broken(const hostsim_unix_client *cli, uint64_t now) { return cli->reset_ms <= now; }
static bool waiting_at(const hostsim_unix_client *cli, uint64_t now) { return !cli->accepted && !cli->refused && cli->arrive_ms <= now; }

static hostsim_unix_client *next_waiting(hostsim_unix *sim, uint64_t now) {
    hostsim_unix_client *found = NULL;
    for (uint32_t index = 0; index < sim->client_count; index++) {
        hostsim_unix_client *cli = &sim->clients[index];
        if (!waiting_at(cli, now)) {
            continue;
        }
        if (found == NULL || cli->arrive_ms < found->arrive_ms) {
            found = cli;
        }
    }
    return found;
}

static bool is_listener(const hostsim_unix *sim, int sock_fd) { return sim->listening && sim->listener_handle >= 0 && sock_fd == sim->listener_handle; }
static bool is_sock_handle(const hostsim_unix *sim, int sock_fd) { return sock_fd >= HOSTSIM_UNIX_FIRST_SOCK_HANDLE && sock_fd < sim->next_sock_handle; }
static int64_t u_socket(void *ctx) {
    hostsim_unix *sim = ctx;
    if (sim->next_sock_handle >= INT_MAX) {
        return -(int64_t)EMFILE;
    }
    int64_t sock_fd = (int64_t)sim->next_sock_handle;
    sim->next_sock_handle++;
    return sock_fd;
}

static int64_t u_lstat(void *ctx, const char *path) {
    const hostsim_unix *sim = ctx;
    if (sim->old_staged && path != NULL && strcmp(path, sim->stage_old) == 0) {
        return sim->old_kind == OLD_OTHER ? PUNIX_KIND_OTHER : PUNIX_KIND_SOCK;
    }
    if (sim->not_socket) {
        return PUNIX_KIND_OTHER;
    }
    return (sim->live_elsewhere || sim->stale_socket || sim->bound) ? PUNIX_KIND_SOCK : -(int64_t)ENOENT;
}

static int64_t u_connect(void *ctx, int sock_fd, const char *path) {
    const hostsim_unix *sim = ctx;
    (void)sock_fd;
    if (sim->old_staged && path != NULL && strcmp(path, sim->stage_old) == 0) {
        return sim->old_kind == OLD_LIVE_SOCK ? 0 : -(int64_t)ECONNREFUSED;
    }
    return (sim->live_elsewhere || sim->listening) ? 0 : -(int64_t)ECONNREFUSED;
}

static int64_t u_mkdir(void *ctx, const char *path) {
    hostsim_unix *sim = ctx;
    if (sim->stage_exists) {
        return -(int64_t)EEXIST;
    }
    copy_str(sim->stage_dir, path);
    sim->stage_exists = true;
    return 0;
}

static int64_t u_bind(void *ctx, int sock_fd, const char *path) {
    hostsim_unix *sim = ctx;
    (void)sock_fd;
    copy_str(sim->stage_sock, path);
    sim->sock_staged = true;
    return 0;
}

static int64_t u_chmod(void *ctx, const char *path, uint32_t mode) {
    hostsim_unix *sim = ctx;
    if (path == NULL || strcmp(path, sim->stage_dir) != 0) {
        sim->stage_mode = mode;
    }
    return 0;
}

static int64_t u_listen(void *ctx, int sock_fd, int backlog) {
    hostsim_unix *sim = ctx;
    (void)backlog;
    if (!is_sock_handle(sim, sock_fd)) {
        return -(int64_t)EBADF;
    }
    refuse_unheard(sim, now_ms(sim));
    sim->listener_handle = sock_fd;
    sim->listening = true;
    return 0;
}

static int64_t u_rename(void *ctx, const char *old_path, const char *new_path) {
    hostsim_unix *sim = ctx;
    if (sim->not_socket || sim->live_elsewhere || sim->stale_socket || sim->bound) {
        return -(int64_t)EEXIST;
    }
    if (sim->old_staged && strcmp(old_path, sim->stage_old) == 0) {
        sim->stale_socket = (sim->old_kind == OLD_STALE_SOCK);
        sim->live_elsewhere = (sim->old_kind == OLD_LIVE_SOCK);
        sim->not_socket = (sim->old_kind == OLD_OTHER);
        sim->old_staged = false;
        sim->old_kind = OLD_NONE;
        return 0;
    }
    copy_str(sim->path, new_path);
    sim->mode = sim->stage_mode;
    sim->bound = true;
    sim->sock_staged = false;
    return 0;
}

static uint8_t take_target(hostsim_unix *sim) {
    if (sim->not_socket) {
        sim->not_socket = false;
        return OLD_OTHER;
    }
    if (sim->live_elsewhere) {
        sim->live_elsewhere = false;
        return OLD_LIVE_SOCK;
    }
    if (sim->stale_socket) {
        sim->stale_socket = false;
        sim->bound = false;
        return OLD_STALE_SOCK;
    }
    if (sim->bound) {
        sim->bound = false;
        return OLD_LIVE_SOCK;
    }
    return OLD_NONE;
}

static int64_t u_rename_move(void *ctx, const char *old_path, const char *new_path) {
    hostsim_unix *sim = ctx;
    (void)old_path;
    uint8_t kind = take_target(sim);
    if (kind == OLD_NONE) {
        return -(int64_t)ENOENT;
    }
    sim->old_kind = kind;
    copy_str(sim->stage_old, new_path);
    sim->old_staged = true;
    return 0;
}

static int64_t u_unlink(void *ctx, const char *path) {
    hostsim_unix *sim = ctx;
    if (sim->old_staged && strcmp(sim->stage_old, path) == 0) {
        sim->old_staged = false;
        sim->old_kind = OLD_NONE;
        return 0;
    }
    if (sim->sock_staged && strcmp(sim->stage_sock, path) == 0) {
        sim->sock_staged = false;
        return 0;
    }
    return -(int64_t)ENOENT;
}

static int64_t u_rmdir(void *ctx, const char *path) {
    hostsim_unix *sim = ctx;
    (void)path;
    sim->stage_exists = false;
    return 0;
}

static int64_t u_accept(void *ctx, int sock_fd) {
    hostsim_unix *sim = ctx;
    uint64_t now = now_ms(sim);
    if (!is_listener(sim, sock_fd)) {
        refuse_unheard(sim, now);
        return -(int64_t)EAGAIN;
    }
    hostsim_unix_client *cli = next_waiting(sim, now);
    if (cli == NULL) {
        return -(int64_t)EAGAIN;
    }
    cli->accepted = true;
    cli->accepted_ms = now;
    sim->moves++;
    return HOSTSIM_UNIX_FIRST_HANDLE + (int64_t)(cli - sim->clients);
}

static uint32_t clamp_u32(size_t val, uint32_t limit) {
    if (val >= (size_t)limit) {
        return limit;
    }
    uint32_t out = 0u;
    size_t rem = val;
    for (uint32_t bit = 0x80000000u; bit != 0u; bit >>= 1) {
        if (rem >= (size_t)bit) {
            rem -= (size_t)bit;
            out |= bit;
        }
    }
    return out;
}

static int64_t u_recv(void *ctx, int sock_fd, void *buf, size_t cap) {
    hostsim_unix *sim = ctx;
    hostsim_unix_client *cli = client_of_fd(sim, sock_fd);
    uint64_t now = now_ms(sim);
    if (cli == NULL || cli->closed) {
        return -(int64_t)EBADF;
    }
    uint32_t give = available(cli, now) - cli->taken;
    if (give == 0u && !broken(cli, now) && !ended(cli, now)) {
        return -(int64_t)EAGAIN;
    }
    sim->moves++;
    if (give == 0u) {
        return broken(cli, now) ? -(int64_t)ECONNRESET : 0;
    }
    give = clamp_u32(cap, give);
    memcpy(buf, cli->request + cli->taken, give);
    cli->taken += give;
    return (int64_t)give;
}

static int64_t u_send(void *ctx, int sock_fd, const void *buf, size_t len) {
    hostsim_unix *sim = ctx;
    hostsim_unix_client *cli = client_of_fd(sim, sock_fd);
    if (cli == NULL || cli->closed) {
        return -(int64_t)EBADF;
    }
    if (broken(cli, now_ms(sim))) {
        return -(int64_t)EPIPE;
    }
    uint32_t room = HOSTSIM_UNIX_ANS_BYTES - cli->answer_len;
    if (room == 0u) {
        return -(int64_t)EAGAIN;
    }
    uint32_t put = clamp_u32(len, room);
    memcpy(cli->answer + cli->answer_len, buf, put);
    cli->answer_len += put;
    sim->moves++;
    return (int64_t)put;
}

static void close_listener(hostsim_unix *sim, uint64_t now) {
    sim->listening = false;
    sim->listener_handle = -1;
    if (sim->bound && !sim->live_elsewhere && !sim->not_socket) {
        sim->stale_socket = true;
    }
    refuse_unheard(sim, now);
}

static int64_t u_close(void *ctx, int sock_fd) {
    hostsim_unix *sim = ctx;
    hostsim_unix_client *cli = client_of_fd(sim, sock_fd);
    uint64_t now = now_ms(sim);
    sim->moves++;
    if (is_listener(sim, sock_fd)) {
        close_listener(sim, now);
        return 0;
    }
    if (cli != NULL) {
        cli->closed = true;
        cli->closes++;
        cli->closed_ms = now;
        return 0;
    }
    return is_sock_handle(sim, sock_fd) ? 0 : -(int64_t)EBADF;
}

static bool handle_ready(hostsim_unix *sim, int sock_fd, bool write) {
    hostsim_unix_client *cli = client_of_fd(sim, sock_fd);
    uint64_t now = now_ms(sim);
    if (is_listener(sim, sock_fd)) {
        return next_waiting(sim, now) != NULL;
    }
    if (cli == NULL || cli->closed) {
        return true;
    }
    if (write) {
        return broken(cli, now) || cli->answer_len < HOSTSIM_UNIX_ANS_BYTES;
    }
    return broken(cli, now) || cli->taken < available(cli, now) || ended(cli, now);
}

static uint64_t sooner(uint64_t moment, uint64_t now, uint64_t next) { return (moment > now && moment < next) ? moment : next; }
static uint64_t listener_due(const hostsim_unix *sim, uint64_t now, uint64_t next) {
    for (uint32_t index = 0; index < sim->client_count; index++) {
        if (!sim->clients[index].accepted && !sim->clients[index].refused) {
            next = sooner(sim->clients[index].arrive_ms, now, next);
        }
    }
    return next;
}

static uint64_t client_due(const hostsim_unix_client *cli, bool write, uint64_t now, uint64_t next) {
    if (!cli->accepted || cli->closed) {
        return next;
    }
    next = sooner(cli->reset_ms, now, next);
    if (write) {
        return next;
    }
    next = sooner(cli->end_ms, now, next);
    for (uint32_t index = 0; index < cli->chunk_count; index++) {
        next = sooner(cli->chunks[index].at_ms, now, next);
    }
    return next;
}

static uint64_t next_due(const hostsim_unix *sim, const unix_watchset *set, uint64_t now) {
    uint64_t next = UINT64_MAX;
    for (size_t index = 0; index < set->count; index++) {
        int sock_fd = set->handles[index];
        if (is_listener(sim, sock_fd)) {
            next = listener_due(sim, now, next);
        } else if (sock_fd >= HOSTSIM_UNIX_FIRST_HANDLE) {
            uint32_t idx = (uint32_t)(sock_fd - HOSTSIM_UNIX_FIRST_HANDLE);
            if (idx < sim->client_count) {
                next = client_due(&sim->clients[idx], set->write, now, next);
            }
        }
    }
    return next;
}

static int64_t wait_on(hostsim_unix *sim, const unix_watchset *set, uint32_t timeout_ms) {
    uint64_t began = now_ms(sim);
    uint32_t ready = 0u;
    for (size_t index = 0; index < set->count; index++) {
        ready += handle_ready(sim, set->handles[index], set->write) ? 1u : 0u;
    }
    if (ready == 0u) {
        uint64_t next = next_due(sim, set, began);
        uint64_t step = (next != UINT64_MAX && next - began <= timeout_ms) ? (next - began) : timeout_ms;
        simclock_advance(active_clock(sim), step);
        refuse_unheard(sim, now_ms(sim));
        for (size_t index = 0; index < set->count; index++) {
            ready += handle_ready(sim, set->handles[index], set->write) ? 1u : 0u;
        }
    }
    return (int64_t)ready;
}

static int64_t u_wait_readable(void *ctx, const int *fds, size_t count, uint32_t timeout_ms) {
    unix_watchset set = {.handles = fds, .count = count, .write = false};
    return wait_on(ctx, &set, timeout_ms);
}
static int64_t u_wait_fd(void *ctx, int sock_fd, bool want_write, uint32_t timeout_ms) {
    unix_watchset set = {.handles = &sock_fd, .count = 1, .write = want_write};
    return wait_on(ctx, &set, timeout_ms) > 0 ? 1 : 0;
}
static const punix_sys_t UNIX_TABLE = {u_socket, u_bind,        u_listen, u_connect, u_lstat,  u_mkdir,
                                       u_chmod,  u_rename,      u_rename_move, u_unlink, u_rmdir, u_accept,
                                       u_recv,   u_send,        u_close,  u_wait_readable, u_wait_fd};
const punix_sys_t *hostsim_unix_table(void) { return &UNIX_TABLE; }
static void reset_unix(hostsim_unix *sim) {
    memset(sim, 0, sizeof *sim);
    sim->listener_handle = -1;
    sim->next_sock_handle = HOSTSIM_UNIX_FIRST_SOCK_HANDLE;
}
void hostsim_unix_init(hostsim_unix *sim, uint64_t start_ms) {
    reset_unix(sim);
    simclock_init(&sim->clock, start_ms);
    sim->clock_ptr = &sim->clock;
}
void hostsim_unix_init_clock(hostsim_unix *sim, simclock_t *clock) {
    reset_unix(sim);
    if (clock != NULL) {
        sim->clock_ptr = clock;
    } else {
        simclock_init(&sim->clock, 0u);
        sim->clock_ptr = &sim->clock;
    }
}
uint64_t hostsim_unix_now(const hostsim_unix *sim) { return now_ms(sim); }
void hostsim_unix_advance(hostsim_unix *sim, uint64_t millis) {
    simclock_advance(active_clock(sim), millis);
    refuse_unheard(sim, now_ms(sim));
}

static hostsim_unix_client *client_at(hostsim_unix *sim, uint32_t client) {
    return (sim == NULL || client == 0u || client > sim->client_count) ? NULL : &sim->clients[client - 1u];
}

static bool add_chunk(hostsim_unix_client *cli, uint64_t at_ms, const void *bytes, uint32_t len) {
    if (cli->chunk_count >= HOSTSIM_UNIX_CHUNKS || len > HOSTSIM_UNIX_REQ_BYTES - cli->request_len) {
        return false;
    }
    if (len > 0u) {
        memcpy(cli->request + cli->request_len, bytes, len);
    }
    cli->request_len += len;
    cli->chunks[cli->chunk_count] = (hostsim_unix_chunk){.at_ms = at_ms, .end = cli->request_len};
    cli->chunk_count++;
    return true;
}

uint32_t hostsim_unix_client_at(hostsim_unix *sim, uint64_t at_ms, const void *bytes, uint32_t len) {
    if (sim == NULL || sim->client_count >= HOSTSIM_UNIX_CLIENTS || len > HOSTSIM_UNIX_REQ_BYTES ||
        (bytes == NULL && len > 0u)) {
        return 0u;
    }
    hostsim_unix_client *cli = &sim->clients[sim->client_count++];
    memset(cli, 0, offsetof(hostsim_unix_client, request));
    cli->arrive_ms = at_ms;
    cli->end_ms = UINT64_MAX;
    cli->reset_ms = UINT64_MAX;
    cli->refused = (!sim->listening && at_ms <= now_ms(sim));
    (void)add_chunk(cli, at_ms, bytes, len);
    return sim->client_count;
}

bool hostsim_unix_client_more(hostsim_unix *sim, uint32_t client, uint64_t at_ms, hostsim_unix_span data) {
    hostsim_unix_client *cli = client_at(sim, client);
    if (cli == NULL || (data.ptr == NULL && data.len > 0u)) {
        return false;
    }
    return add_chunk(cli, at_ms, data.ptr, data.len);
}

bool hostsim_unix_client_end(hostsim_unix *sim, uint32_t client, uint64_t at_ms) {
    hostsim_unix_client *cli = client_at(sim, client);
    if (cli == NULL) {
        return false;
    }
    cli->end_ms = at_ms;
    return true;
}

bool hostsim_unix_client_reset(hostsim_unix *sim, uint32_t client, uint64_t at_ms) {
    hostsim_unix_client *cli = client_at(sim, client);
    if (cli == NULL) {
        return false;
    }
    cli->reset_ms = at_ms;
    return true;
}

const hostsim_unix_client *hostsim_unix_client_of(const hostsim_unix *sim, uint32_t client) {
    return (sim == NULL || client == 0u || client > sim->client_count) ? NULL : &sim->clients[client - 1u];
}

bool hostsim_unix_settled(const hostsim_unix *sim, uint32_t client) {
    const hostsim_unix_client *cli = hostsim_unix_client_of(sim, client);
    return cli != NULL && (cli->closed || cli->refused);
}
