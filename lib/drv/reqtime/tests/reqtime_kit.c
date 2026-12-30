#include "lib/drv/reqtime/tests/reqtime_kit.h"

#include <errno.h>
#include <string.h>

enum { LISTENER_FD = 9, STORAGE = REQTIME_KIT_BYTES + 64 * 1024, MICROS_PER_MILLI = 1000, SECONDS_PER_DAY = 86400 };

reqtime reqtime_kit_times;
plis_t reqtime_kit_listener;
reqtime_kit_net reqtime_kit_wire;
simfs_t reqtime_kit_disk;

static _Alignas(16) unsigned char storage[STORAGE];
static simclock_t clock;
static uint64_t now_us;
static uint32_t days_gone;
static reqtime_line *line;

static uint64_t read_micros(void *context) {
    const uint64_t *micros = context;
    return *micros;
}

void reqtime_kit_pass(uint64_t micros) {
    now_us += micros;
    simclock_wall_set(&clock, REQTIME_KIT_WALL_S + (int64_t)days_gone * SECONDS_PER_DAY + (int64_t)(now_us / 1000000u),
                      (uint16_t)(now_us / MICROS_PER_MILLI % MICROS_PER_MILLI));
}

void reqtime_kit_day(uint32_t days) {
    days_gone += days;
    reqtime_kit_pass(0);
}

static int64_t net_socket(void *context) {
    (void)context;
    return LISTENER_FD;
}

static int64_t net_reuse(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static int64_t net_bind(void *context, int descriptor, const uint8_t address[4], uint16_t port) {
    (void)address;
    (void)port;
    return net_reuse(context, descriptor);
}

static int64_t net_listen(void *context, int descriptor, int backlog) {
    (void)backlog;
    return net_reuse(context, descriptor);
}

static int64_t net_name(void *context, int descriptor, uint16_t *port) {
    *port = 1;
    return net_reuse(context, descriptor);
}

static int64_t net_accept(void *context, int descriptor) {
    reqtime_kit_net *net = context;
    (void)descriptor;
    if (net->waiting == 0) return -EAGAIN;
    net->waiting--;
    net->next++;
    return net->next - 1;
}

static int64_t net_recv(void *context, int descriptor, void *bytes, size_t capacity) {
    reqtime_kit_net *net = context;
    size_t len = net->given == NULL ? 0 : strlen(net->given);
    (void)descriptor;
    if (len == 0) return -EAGAIN;
    if (len > capacity) len = capacity;
    memcpy(bytes, net->given, len);
    net->given = NULL;
    return (int64_t)len;
}

static int64_t net_send(void *context, int descriptor, const void *bytes, size_t len) {
    const reqtime_kit_net *net = context;
    (void)descriptor;
    (void)bytes;
    reqtime_kit_pass(net->send_us);
    if (net->takes < 0) return net->takes;
    return net->takes > 0 && (size_t)net->takes < len ? net->takes : (int64_t)len;
}

static int64_t net_close(void *context, int descriptor) {
    reqtime_kit_net *net = context;
    (void)descriptor;
    net->closed++;
    return 0;
}

static int64_t net_wait(void *context, const int *descriptors, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)descriptors;
    (void)count;
    reqtime_kit_pass((uint64_t)timeout_ms * MICROS_PER_MILLI);
    return 0;
}

static int64_t net_wait_fd(void *context, int descriptor, bool want_write, uint32_t timeout_ms) {
    (void)want_write;
    return net_wait(context, &descriptor, 1, timeout_ms);
}

static const plis_sys_t NET = {
    .socket = net_socket, .reuse_addr = net_reuse, .bind = net_bind, .listen = net_listen, .getsockname = net_name,
    .accept = net_accept, .recv = net_recv, .send = net_send, .close = net_close, .wait_readable = net_wait, .wait_fd = net_wait_fd,
};

bool reqtime_kit_limits(uint64_t day_bytes, uint64_t folder_bytes) {
    const reqtime_config config = {.clock = {.context = &now_us, .now_us = read_micros},
                                   .wall = simclock_wall_port(&clock),
                                   .files = simfs_port(&reqtime_kit_disk),
                                   .limits = {.day_bytes = day_bytes, .folder_bytes = folder_bytes}};
    return reqtime_init(&reqtime_kit_times, &config);
}

bool reqtime_kit_start(timerow_kind kind) {
    uint16_t port = 0;
    now_us = 5000000;
    days_gone = 0;
    simclock_init(&clock, 1);
    reqtime_kit_pass(0);
    reqtime_kit_wire = (reqtime_kit_net){.next = REQTIME_KIT_FIRST_FD};
    if (!simfs_init(&reqtime_kit_disk, storage, sizeof storage, REQTIME_KIT_FILES, REQTIME_KIT_BYTES)) return false;
    if (!reqtime_kit_limits(REQTIME_DAY_BYTES, REQTIME_FOLDER_BYTES)) return false;
    if (!plis_init(&reqtime_kit_listener, &NET, &reqtime_kit_wire)) return false;
    line = reqtime_listen(&reqtime_kit_times, &reqtime_kit_listener, kind);
    return line != NULL && plis_listen(&reqtime_kit_listener, &port) == PLIS_OK;
}

reqtime_line *reqtime_kit_line(void) { return line; }

uint32_t reqtime_kit_connect(void) {
    uint32_t conn = PLIS_ROOM_CONN;
    reqtime_kit_wire.waiting = 1;
    return plis_accept(&reqtime_kit_listener, &conn) == PLIS_OK ? conn : PLIS_ROOM_CONN;
}

bool reqtime_kit_take(uint32_t conn, const char *bytes) {
    char room[256];
    size_t got = 0;
    reqtime_kit_wire.given = bytes;
    return plis_recv(&reqtime_kit_listener, conn, room, sizeof room, &got) == PLIS_OK && got == strlen(bytes);
}

bool reqtime_kit_send(uint32_t conn, const char *bytes) {
    size_t sent = 0;
    return plis_send(&reqtime_kit_listener, conn, bytes, strlen(bytes), &sent) == PLIS_OK;
}

const timerow *reqtime_kit_close(uint32_t conn) {
    uint32_t held = reqtime_kit_times.store.held;
    if (plis_close_conn(&reqtime_kit_listener, conn) != PLIS_OK) return NULL;
    return reqtime_kit_times.store.held == held + 1u ? &reqtime_kit_times.store.rows[held] : NULL;
}

void reqtime_kit_row(void) {
    reqtime_turn_begin(&reqtime_kit_times);
    reqtime_kit_pass(REQTIME_SLOW_TURN_US + 1);
    reqtime_turn_end(&reqtime_kit_times, core_str_from_cstr("run"));
}

static uint32_t read_folder(ports_kfs_dirent_t *entries) {
    ports_kfs_t files = simfs_port(&reqtime_kit_disk);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){NULL, 0}, entries, REQTIME_KIT_FILES, &count, &more) != PORTS_KFS_OK) return 0;
    return count;
}

uint64_t reqtime_kit_size(const char *name) {
    static ports_kfs_dirent_t entries[REQTIME_KIT_FILES];
    uint32_t count = read_folder(entries);
    for (uint32_t index = 0; index < count; index++) {
        if (strcmp(entries[index].name, name) == 0) return entries[index].size;
    }
    return 0;
}

uint32_t reqtime_kit_count(void) {
    static ports_kfs_dirent_t entries[REQTIME_KIT_FILES];
    return read_folder(entries);
}
