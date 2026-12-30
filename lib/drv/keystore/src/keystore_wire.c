#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/keystore/src/keystore_internal.h"

static baoread_want want_of(keystore_stage stage) {
    if (stage == KEYSTORE_ASK_SEAL) return BAOREAD_SEAL;
    if (stage == KEYSTORE_ASK_TOKEN) return BAOREAD_TOKEN;
    return stage == KEYSTORE_ASK_VERSION ? BAOREAD_VERSION : BAOREAD_VALUE;
}

void keystore_wire_close(keystore *store) {
    keystore_wire *wire = &store->wire;
    if (wire->open) (void)store->config.sys->close(store->config.sys_context, wire->descriptor);
    keystore_forget(wire, sizeof *wire);
    wire->descriptor = -1;
}

keystore_motion keystore_wire_open(keystore *store) {
    const keystore_config *config = &store->config;
    keystore_wire *wire = &store->wire;
    int64_t opened;
    keystore_wire_close(store);
    if (!keystore_ask_build(store) || !http_parser_init(&wire->head)) return KEYSTORE_GARBLED;
    if (!baoread_start(&wire->body, want_of(store->job.stage))) return KEYSTORE_GARBLED;
    opened = config->sys->socket(config->sys_context);
    if (opened < 0 || !core_narrow_i32(opened, &wire->descriptor)) return KEYSTORE_BROKE;
    wire->open = true;
    wire->sending = true;
    if (config->sys->connect(config->sys_context, wire->descriptor, store->socket) < 0) return KEYSTORE_BROKE;
    return KEYSTORE_WAITS_WRITE;
}

static bool may_go_on(keystore *store) {
    keystore_job *job = &store->job;
    if (job->looks && job->steps >= KEYSTORE_TURN_STEPS) return false;
    job->steps++;
    return keystore_now(store) < job->deadline_ms;
}

static bool only_waits(int64_t result) { return result == -EAGAIN || result == -EINTR; }

static keystore_motion send_more(keystore *store) {
    const keystore_config *config = &store->config;
    keystore_wire *wire = &store->wire;
    while (wire->ask_sent < wire->ask_len) {
        size_t left = wire->ask_len - wire->ask_sent;
        int64_t sent;
        if (!may_go_on(store)) return KEYSTORE_WAITS_WRITE;
        sent = config->sys->send(config->sys_context, wire->descriptor, wire->ask + wire->ask_sent, left);
        if (only_waits(sent)) return KEYSTORE_WAITS_WRITE;
        if (sent <= 0 || (uint64_t)sent > left) return KEYSTORE_BROKE;
        wire->ask_sent += (size_t)sent;
    }
    keystore_forget(wire->ask, sizeof wire->ask);
    wire->sending = false;
    return KEYSTORE_WAITS_READ;
}

static bool take_event(keystore_wire *wire, const http_event_t *event) {
    if (event->kind == HTTP_EV_STATUS && (event->status < 0 || !core_narrow_u16((uint64_t)event->status, &wire->status))) return false;
    if (event->kind == HTTP_EV_END) wire->ended = true;
    if (event->kind == HTTP_EV_BODY && wire->status == HTTP_STATUS_OK) return baoread_feed(&wire->body, event->data);
    return true;
}

static bool take_piece(keystore_wire *wire, size_t len) {
    core_str_t input = {.ptr = wire->piece, .len = len};
    http_event_t event;
    bool good = true;
    do {
        good = http_parser_next(&wire->head, &input, &event) == HTTP_OK && take_event(wire, &event);
    } while (good && !wire->ended && event.kind != HTTP_EV_NONE);
    keystore_forget(wire->piece, len);
    return good;
}

static keystore_motion take_close(keystore_wire *wire) {
    http_event_t event;
    if (http_parser_eof(&wire->head, &event) != HTTP_OK) return KEYSTORE_GARBLED;
    return take_event(wire, &event) && wire->ended ? KEYSTORE_ANSWERED : KEYSTORE_GARBLED;
}

static keystore_motion read_more(keystore *store) {
    const keystore_config *config = &store->config;
    keystore_wire *wire = &store->wire;
    while (!wire->ended) {
        int64_t got;
        if (!may_go_on(store)) return KEYSTORE_WAITS_READ;
        got = config->sys->recv(config->sys_context, wire->descriptor, wire->piece, sizeof wire->piece);
        if (only_waits(got)) return KEYSTORE_WAITS_READ;
        if (got == 0) return take_close(wire);
        if (got < 0 || (uint64_t)got > sizeof wire->piece) return KEYSTORE_BROKE;
        uint64_t total = (uint64_t)wire->received + (uint64_t)got;
        if (total > KEYSTORE_ANSWER_MOST || !core_narrow_u32(total, &wire->received) || !take_piece(wire, (size_t)got)) return KEYSTORE_GARBLED;
    }
    return KEYSTORE_ANSWERED;
}

keystore_motion keystore_wire_step(keystore *store) {
    if (store->wire.sending) {
        keystore_motion sent = send_more(store);
        if (sent != KEYSTORE_WAITS_READ) return sent;
    }
    return read_more(store);
}
