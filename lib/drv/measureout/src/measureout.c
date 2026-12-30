#include "lib/drv/measureout/measureout.h"

#include <string.h>

const char measureout_place[] = "/run/measure/sources.sock";

static const uint32_t MEASUREOUT_WAIT_FACTOR = 2u;

static size_t least_of(size_t left, size_t right) {
    return left < right ? left : right;
}

static bool set_source(measureout *out, const measureout_settings *settings) {
    unsigned char bytes[MEASUREOUT_SOURCE_BYTES] = {0};
    measure_source source = settings->source;
    measureframe_record record = {.entry = &measure_source_entry, .bytes = bytes, .time_us = settings->time_us};
    if (settings->program.len == 0u || settings->program.len > MEASURE_LABEL_MOST) return false;
    memcpy(bytes + sizeof source, settings->program.ptr, settings->program.len);
    memcpy(&source.label_bytes, &settings->program.len, sizeof source.label_bytes);
    memcpy(bytes, &source, sizeof source);
    record.len = sizeof source;
    record.len += source.label_bytes;
    out->source = source.source;
    return measureframe_write(out->source_frame, &out->source_bytes, &record) == MEASUREFRAME_OK;
}

static bool set_line(measureout *out, const measureout_settings *settings) {
    const qmp_io_config line = {.sys = settings->sys != NULL ? settings->sys : &qmp_sys_libc,
                                .sys_ctx = settings->sys_context, .rx_buf = &out->unread, .rx_cap = sizeof out->unread};
    out->place = settings->place.len > 0u ? settings->place : core_str_from_cstr(measureout_place);
    return out->place.len <= QMP_SOCKET_PATH_MAX && qmp_io_init(&out->line, &line);
}

bool measureout_init(measureout *out, const measureout_settings *settings) {
    memset(out, 0, sizeof *out);
    if (settings->off) return true;
    if (settings->buffer == NULL || settings->buffer_bytes < MEASUREOUT_BUFFER_LEAST || settings->buffer_bytes > INT32_MAX) return false;
    out->buffer = settings->buffer;
    out->size = settings->buffer_bytes;
    out->wait_ms = MEASUREOUT_FIRST_WAIT_MS;
    out->is_on = set_source(out, settings) && set_line(out, settings);
    return out->is_on;
}

static bool has_room(const measureout *out, size_t bytes) {
    return bytes <= out->size - out->used;
}

static bool put(measureout *out, const measureframe_record *record) {
    uint32_t len = 0;
    size_t place = (out->first + out->used) % out->size;
    size_t before_end = 0;
    if (measureframe_write(out->frame, &len, record) != MEASUREFRAME_OK) return false;
    before_end = least_of(len, out->size - place);
    memcpy(out->buffer + place, out->frame, before_end);
    memcpy(out->buffer, out->frame + before_end, len - before_end);
    out->used += len;
    return true;
}

static void put_lost(measureout *out) {
    const measure_lost lost = {.source = out->source, .stage = MEASURE_LOST_BY_SENDER, .dropped = out->dropped, .total = out->dropped_total};
    const measureframe_record record = {&measure_lost_entry, (const unsigned char *)&lost, out->dropped_us, sizeof lost};
    if (out->dropped > 0u && put(out, &record)) out->dropped = 0;
}

void measureout_say(measureout *out, const measureframe_record *record) {
    uint32_t before = out->dropped > 0u ? MEASUREOUT_LOST_BYTES : 0u;
    if (!out->is_on) return;
    if (record->len <= MEASUREFRAME_BODY_MOST && has_room(out, before + MEASUREFRAME_HEAD_BYTES + record->len)) {
        put_lost(out);
        if (put(out, record)) return;
    }
    out->dropped++;
    out->dropped_total++;
    out->dropped_us = record->time_us;
}

static void hang_up(measureout *out) {
    qmp_io_drop(&out->line);
    out->taken = 0;
    out->source_taken = 0;
    out->try_at_ms = out->now_ms + out->wait_ms;
    out->wait_ms = out->wait_ms < MEASUREOUT_LAST_WAIT_MS / MEASUREOUT_WAIT_FACTOR ? MEASUREOUT_WAIT_FACTOR * out->wait_ms : MEASUREOUT_LAST_WAIT_MS;
}

static bool is_connected(measureout *out) {
    if (qmp_io_is_open(&out->line)) return true;
    if (out->now_ms < out->try_at_ms) return false;
    if (qmp_io_connect(&out->line, out->place) != QMP_IO_OK) {
        hang_up(out);
        return false;
    }
    out->wait_ms = MEASUREOUT_FIRST_WAIT_MS;
    return true;
}

static size_t send_some(measureout *out, const unsigned char *bytes, size_t len) {
    size_t sent = 0;
    qmp_io_rc answer = qmp_io_send(&out->line, bytes, len, &sent);
    if (answer == QMP_IO_OK) return sent;
    if (answer != QMP_IO_AGAIN) hang_up(out);
    return 0;
}

static bool send_source(measureout *out) {
    while (out->source_taken < out->source_bytes) {
        size_t sent = send_some(out, out->source_frame + out->source_taken, out->source_bytes - out->source_taken);
        if (sent == 0u) return false;
        out->source_taken += sent;
    }
    return true;
}

static uint32_t first_length(const measureout *out) {
    unsigned char bytes[sizeof(uint32_t)];
    uint32_t length = 0;
    for (uint32_t index = 0; index < sizeof bytes; index++) bytes[index] = out->buffer[(out->first + index) % out->size];
    memcpy(&length, bytes, sizeof length);
    return length;
}

static void free_whole_frames(measureout *out) {
    while (out->taken > 0u) {
        uint32_t length = first_length(out);
        if (out->taken < length) return;
        out->first = (out->first + length) % out->size;
        out->used -= length;
        out->taken -= length;
    }
}

static bool is_sent(const measureout *out) { return out->taken >= out->used; }

static void send_buffer(measureout *out) {
    while (!is_sent(out)) {
        size_t place = (out->first + out->taken) % out->size;
        size_t sent = send_some(out, out->buffer + place, least_of(out->used - out->taken, out->size - place));
        if (sent == 0u) return;
        out->taken += sent;
        free_whole_frames(out);
    }
}

void measureout_turn(measureout *out, uint64_t now_ms) {
    bool is_all_sent = false;
    out->now_ms = now_ms;
    if (!out->is_on || !is_connected(out) || !send_source(out)) return;
    send_buffer(out);
    is_all_sent = is_sent(out);
    if (out->dropped == 0u || !has_room(out, MEASUREOUT_LOST_BYTES)) return;
    put_lost(out);
    if (is_all_sent) send_buffer(out);
}

void measureout_close(measureout *out) {
    if (out->is_on) qmp_io_drop(&out->line);
    out->is_on = false;
}
