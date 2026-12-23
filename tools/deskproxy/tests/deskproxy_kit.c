#include "tools/deskproxy/tests/deskproxy_kit.h"

#include <errno.h>
#include <string.h>

static deskproxy_kit_world kit_world;
static deskproxy_work kit_work;

deskproxy_kit_world *deskproxy_kit_state(void) { return &kit_world; }

deskproxy_work *deskproxy_kit_work(void) { return &kit_work; }

static size_t kit_least(size_t left, size_t right) { return left < right ? left : right; }

static deskproxy_kit_end *kit_end(int32_t sock) {
    return sock == DESKPROXY_KIT_GUEST ? &kit_world.guest : &kit_world.outside;
}

static bool kit_has_news(const deskproxy_kit_end *end) {
    return end->input_used < end->input_length || !end->silent_after;
}

static bool kit_resolve(void *ctx, const char *name, deskproxy_found *out) {
    deskproxy_kit_net *net = &kit_world.net;
    (void)ctx;
    net->resolve_calls++;
    strncpy(net->resolved, name, sizeof net->resolved - 1u);
    *out = net->found;
    return out->count > 0u;
}

static int64_t kit_socket(void *ctx, uint8_t family) {
    (void)ctx;
    (void)family;
    if (kit_world.net.socket_result >= 0) {
        kit_world.net.open_sockets++;
    }
    return kit_world.net.socket_result;
}

static int64_t kit_connect(void *ctx, int32_t sock, const pnet_addr_t *address, uint16_t port) {
    deskproxy_kit_net *net = &kit_world.net;
    uint32_t call = net->connect_calls;
    (void)ctx;
    (void)sock;
    if (call >= DESKPROXY_KIT_TRIES) {
        return -ECONNREFUSED;
    }
    net->connected[call] = *address;
    net->ports[call] = port;
    net->connect_calls++;
    return net->connect_result[call];
}

static int64_t kit_so_error(void *ctx, int32_t sock) {
    (void)ctx;
    (void)sock;
    return kit_world.net.late_result;
}

static uint64_t kit_ready_at(int32_t sock, uint32_t events) {
    const deskproxy_kit_end *end = kit_end(sock);
    uint64_t soonest = UINT64_MAX;
    if ((events & PNET_POLL_IN) != 0u && kit_has_news(end)) {
        soonest = end->readable_at;
    }
    if ((events & PNET_POLL_OUT) != 0u && end->writable_at < soonest) {
        soonest = end->writable_at;
    }
    if ((events & PNET_PAIR_GONE) != 0u && end->gone_at < soonest) {
        soonest = end->gone_at;
    }
    return soonest;
}

static bool kit_pass_time(uint64_t ready_at, int64_t timeout_ms) {
    uint64_t limit = kit_world.now + (uint64_t)timeout_ms;
    if (ready_at > limit) {
        kit_world.now = limit;
        return false;
    }
    if (ready_at > kit_world.now) {
        kit_world.now = ready_at;
    }
    return true;
}

static bool kit_interrupted(void) {
    if (kit_world.interrupts == 0u) {
        return false;
    }
    kit_world.interrupts--;
    return true;
}

static bool kit_connect_hangs(int32_t sock) { return sock == DESKPROXY_KIT_OUTSIDE && kit_world.net.connect_hangs; }

static int64_t kit_poll(void *ctx, int32_t sock, uint32_t events, int64_t timeout_ms) {
    (void)ctx;
    if (kit_interrupted()) {
        return -EINTR;
    }
    uint64_t ready_at = kit_connect_hangs(sock) ? UINT64_MAX : kit_ready_at(sock, events);
    return kit_pass_time(ready_at, timeout_ms) ? 1 : 0;
}

static int64_t kit_send(void *ctx, int32_t sock, const void *bytes, size_t length) {
    deskproxy_kit_end *end = kit_end(sock);
    (void)ctx;
    if (end->output_used >= end->send_breaks_at) {
        return -EPIPE;
    }
    if (kit_world.now < end->writable_at) {
        return -EAGAIN;
    }
    size_t taken = kit_least(kit_least(length, end->accept), DESKPROXY_KIT_OUTPUT - end->output_used);
    memcpy(end->output + end->output_used, bytes, taken);
    end->output_used += taken;
    end->writable_at = kit_world.now + end->write_pause;
    return (int64_t)taken;
}

static int64_t kit_recv(void *ctx, int32_t sock, void *bytes, size_t cap) {
    deskproxy_kit_end *end = kit_end(sock);
    (void)ctx;
    if (kit_world.now < end->readable_at) {
        return -EAGAIN;
    }
    if (end->input_used == end->input_length) {
        return end->silent_after ? -EAGAIN : end->last_result;
    }
    size_t taken = kit_least(kit_least(cap, end->take), end->input_length - end->input_used);
    memcpy(bytes, end->input + end->input_used, taken);
    end->input_used += taken;
    end->readable_at = kit_world.now + end->read_pause;
    return (int64_t)taken;
}

static int64_t kit_close(void *ctx, int32_t sock) {
    (void)ctx;
    (void)sock;
    kit_world.net.open_sockets--;
    return 0;
}

static uint64_t kit_now(void *ctx) {
    (void)ctx;
    return kit_world.now;
}

static int64_t kit_set_nonblocking(void *ctx, int32_t sock) {
    (void)ctx;
    (void)sock;
    return kit_world.nonblocking_result;
}

static int64_t kit_finish_sending(void *ctx, int32_t sock) {
    deskproxy_kit_end *end = kit_end(sock);
    (void)ctx;
    end->finished_count++;
    end->finished_at = kit_world.now;
    end->other_output_at_finish = end == &kit_world.guest ? kit_world.outside.output_used : kit_world.guest.output_used;
    return 0;
}

static uint32_t kit_events(int32_t sock, uint32_t want) {
    uint32_t ready = 0u;
    if ((want & PNET_POLL_IN) != 0u && kit_ready_at(sock, PNET_POLL_IN) <= kit_world.now) {
        ready |= PNET_POLL_IN;
    }
    if ((want & PNET_POLL_OUT) != 0u && kit_ready_at(sock, PNET_POLL_OUT) <= kit_world.now) {
        ready |= PNET_POLL_OUT;
    }
    if ((want & PNET_PAIR_GONE) != 0u && kit_end(sock)->gone_at <= kit_world.now) {
        ready |= PNET_PAIR_GONE;
    }
    return ready;
}

static int64_t kit_wait(void *ctx, pnet_pair_wait_t *both, int32_t timeout_ms) {
    uint64_t first = kit_ready_at(both->sock[0], both->want[0]);
    uint64_t second = kit_ready_at(both->sock[1], both->want[1]);
    (void)ctx;
    kit_world.waits++;
    if (kit_world.wait_result < 0) {
        return kit_world.wait_result;
    }
    if (kit_interrupted()) {
        return -EINTR;
    }
    if (!kit_pass_time(first < second ? first : second, timeout_ms)) {
        return 0;
    }
    both->ready[0] = kit_events(both->sock[0], both->want[0]);
    both->ready[1] = kit_events(both->sock[1], both->want[1]);
    return 1;
}

static int64_t kit_local_socket(void *ctx) {
    (void)ctx;
    if (kit_world.net.local_socket >= 0) {
        kit_world.net.open_sockets++;
    }
    return kit_world.net.local_socket;
}

static int64_t kit_local_connect(void *ctx, int32_t sock, const char *path) {
    (void)ctx;
    (void)sock;
    kit_world.net.local_calls++;
    strncpy(kit_world.net.local_path, path, sizeof kit_world.net.local_path - 1u);
    return kit_world.net.local_result;
}

static void kit_record(void *context, const deskproxy_record *record) {
    (void)context;
    kit_world.record_count++;
    kit_world.verdict = record->verdict;
    kit_world.guest_output_at_record = kit_world.guest.output_used;
    size_t length = deskproxy_line_write(record, 0, kit_world.record_line, sizeof kit_world.record_line - 1u);
    kit_world.record_line[length] = '\0';
}

static const pnet_sys_t kit_net = {NULL,     kit_socket, kit_connect, kit_so_error, kit_poll,
                                   kit_send, kit_recv,   kit_close,   kit_now};
static const pnet_pair_sys_t kit_pair = {kit_set_nonblocking, kit_finish_sending, kit_wait};
static const punix_sys_t kit_local = {.socket = kit_local_socket, .connect = kit_local_connect};

static void kit_end_reset(deskproxy_kit_end *end) {
    memset(end, 0, sizeof *end);
    end->input = "";
    end->take = SIZE_MAX;
    end->accept = SIZE_MAX;
    end->send_breaks_at = SIZE_MAX;
    end->gone_at = UINT64_MAX;
}

void deskproxy_kit_reset(const char *hosts) {
    memset(&kit_world, 0, sizeof kit_world);
    kit_end_reset(&kit_world.guest);
    kit_end_reset(&kit_world.outside);
    kit_world.now = 1000u;
    kit_world.net.socket_result = DESKPROXY_KIT_OUTSIDE;
    kit_world.net.local_socket = DESKPROXY_KIT_LOCAL;
    deskproxy_kit_v4(0x08080404u);
    kit_work.world = (deskproxy_world){kit_resolve, &kit_net, &kit_pair, &kit_local, NULL};
    kit_work.note = (deskproxy_note){NULL, kit_record};
    kit_work.options = (deskproxy_options){"/hosts", "/log", NULL, NULL};
    (void)deskproxy_hosts_read(&kit_work.hosts, core_str_from_cstr(hosts));
}

void deskproxy_kit_input(deskproxy_kit_end *end, const char *text) {
    end->input = text;
    end->input_length = strlen(text);
}

void deskproxy_kit_address(const uint8_t *bytes, uint8_t family) {
    deskproxy_kit_net *net = &kit_world.net;
    pnet_addr_t *slot = &net->found.rows[net->found.count];
    slot->family = family;
    memcpy(slot->ip, bytes, family == PNET_V4 ? 4u : 16u);
    net->found.count++;
}

void deskproxy_kit_v4(uint32_t word) {
    const uint8_t bytes[4] = {(uint8_t)(word >> 24), (uint8_t)(word >> 16 & 0xffu), (uint8_t)(word >> 8 & 0xffu),
                              (uint8_t)(word & 0xffu)};
    deskproxy_kit_address(bytes, PNET_V4);
}

deskproxy_verdict deskproxy_kit_serve(void) { return deskproxy_serve(&kit_work, DESKPROXY_KIT_GUEST); }

bool deskproxy_kit_said(const deskproxy_kit_end *end, const char *text) {
    size_t length = strlen(text);
    return end->output_used == length && memcmp(end->output, text, length) == 0;
}

bool deskproxy_kit_refused(const char *line) {
    static const char answer[] = "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    return kit_world.record_count == 1u && strcmp(kit_world.record_line, line) == 0 &&
           deskproxy_kit_said(&kit_world.guest, answer) && kit_world.outside.output_used == 0u &&
           kit_world.guest.finished_count == 1u && kit_world.net.open_sockets == 0;
}

bool deskproxy_kit_left_unanswered(const char *line) {
    return kit_world.record_count == 1u && strcmp(kit_world.record_line, line) == 0 && kit_world.guest.output_used == 0u &&
           kit_world.outside.output_used == 0u && kit_world.net.resolve_calls == 0u && kit_world.net.open_sockets == 0;
}
