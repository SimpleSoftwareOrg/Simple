#include <errno.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/sim/readsim/readsim.h"

enum { QUESTION_WORD_BYTES = sizeof "read " - 1 };

static int32_t readsim_socket(void *context) {
    (void)context;
    return READSIM_DESCRIPTOR;
}

static int64_t readsim_connect(void *context, int32_t descriptor, const char *socket_path) {
    readsim *sim = context;
    (void)descriptor;
    if (sim->refuses || socket_path == NULL) {
        return -(int64_t)ECONNREFUSED;
    }
    sim->open = true;
    sim->hung_up = false;
    sim->connects++;
    return 0;
}

static int64_t readsim_poll_out(void *context, int32_t descriptor) {
    (void)context;
    (void)descriptor;
    return 1;
}

static int64_t readsim_so_error(void *context, int32_t descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static int64_t readsim_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    readsim *sim = context;
    (void)descriptor;
    if (!sim->open || sim->hung_up) {
        return -(int64_t)EPIPE;
    }
    size_t take = sim->send_chunk > 0u && len > sim->send_chunk ? sim->send_chunk : len;
    if (take > sizeof sim->sent - 1u - sim->sent_len) {
        sim->sent_len = 0u;
    }
    memcpy(sim->sent + sim->sent_len, buf, take);
    sim->sent_len += take;
    sim->sent[sim->sent_len] = '\0';
    return (int64_t)take;
}

static int64_t readsim_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    readsim *sim = context;
    size_t left = sim->inbound_len - sim->inbound_taken;
    size_t take = left > cap ? cap : left;
    (void)descriptor;
    if (take == 0u) {
        return sim->hung_up ? 0 : -(int64_t)EAGAIN;
    }
    take = sim->recv_chunk > 0u && take > sim->recv_chunk ? sim->recv_chunk : take;
    memcpy(buf, sim->inbound + sim->inbound_taken, take);
    sim->inbound_taken += take;
    return (int64_t)take;
}

static int64_t readsim_close(void *context, int32_t descriptor) {
    readsim *sim = context;
    (void)descriptor;
    sim->open = false;
    sim->closes++;
    sim->inbound_len = 0u;
    sim->inbound_taken = 0u;
    return 0;
}

void readsim_reset(readsim *sim) {
    memset(sim, 0, sizeof *sim);
}

qmp_sys readsim_sys(void) {
    return (qmp_sys){readsim_socket, readsim_connect, readsim_poll_out, readsim_so_error, readsim_send,
                     readsim_recv, readsim_close};
}

bool readsim_say(readsim *sim, const char *bytes, size_t len) {
    if (len > sizeof sim->inbound - sim->inbound_len) {
        return false;
    }
    if (len > 0u) {
        memcpy(sim->inbound + sim->inbound_len, bytes, len);
        sim->inbound_len += len;
    }
    return true;
}

bool readsim_say_text(readsim *sim, const char *text) {
    return readsim_say(sim, text, strlen(text));
}

void readsim_hang_up(readsim *sim) {
    sim->hung_up = true;
}

const char *readsim_last_question(const readsim *sim) {
    size_t start = sim->sent_len > 0u ? sim->sent_len - 1u : 0u;
    while (start > 0u && sim->sent[start - 1u] != '\n') {
        start--;
    }
    return sim->sent + start;
}

uint32_t readsim_asked(const readsim *sim, uint32_t *number) {
    uint32_t lines = 0u;
    for (size_t index = 0u; index < sim->sent_len; index++) {
        lines += sim->sent[index] == '\n' ? 1u : 0u;
    }
    const char *last = readsim_last_question(sim);
    uint32_t value = 0u;
    for (size_t index = QUESTION_WORD_BYTES; index < strlen(last); index++) {
        unsigned char byte = (unsigned char)last[index];
        if (byte < '0' || byte > '9') {
            break;
        }
        value = value * CORE_DECIMAL_BASE + (uint32_t)(byte - '0');
    }
    *number = value;
    return lines;
}
