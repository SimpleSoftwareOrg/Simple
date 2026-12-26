#include "lib/drv/measureout/tests/measureout_kit.h"

#include <errno.h>
#include <string.h>

enum { KIT_HANDLE = 5, KIT_PATIENCE = 1000 };

static int32_t kit_socket(void *context) {
    (void)context;
    return KIT_HANDLE;
}

static int64_t kit_connect(void *context, int32_t descriptor, const char *socket_path) {
    measureout_kit *kit = context;
    (void)descriptor;
    kit->tries++;
    memcpy(kit->place, socket_path, strlen(socket_path) + 1u);
    if (!kit->is_there) return -(int64_t)ENOENT;
    measureout_kit_begin(kit);
    return 0;
}

static int64_t kit_none(void *context, int32_t descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static int64_t kit_refuse(measureout_kit *kit) {
    kit->refusals++;
    if (kit->refusals > 1u) kit->waits++;
    return kit->refusals > KIT_PATIENCE ? -(int64_t)EPIPE : -(int64_t)EAGAIN;
}

static int64_t kit_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    measureout_kit *kit = context;
    uint64_t most = kit->room < kit->lives ? kit->room : kit->lives;
    (void)descriptor;
    if (kit->lives == 0u) kit->is_there = false;
    if (!kit->is_there) return -(int64_t)EPIPE;
    if (most == 0u) return kit_refuse(kit);
    if (most > len) most = len;
    kit->room -= most;
    kit->lives -= most;
    measureout_kit_take(kit, buf, (size_t)most);
    return (int64_t)most;
}

static int64_t kit_receive(void *context, int32_t descriptor, void *buf, size_t cap) {
    (void)context;
    (void)descriptor;
    (void)buf;
    (void)cap;
    return -(int64_t)EAGAIN;
}

static const qmp_sys kit_sys = {kit_socket, kit_connect, kit_none, kit_none, kit_send, kit_receive, kit_none};

void measureout_kit_begin(measureout_kit *kit) {
    kit->connections++;
    kit->halves += kit->held > 0u ? 1u : 0u;
    kit->held = 0;
    kit->has_source = false;
}

static bool is_the_source(const measureframe_record *record) {
    measure_source source;
    if (record->entry != &measure_source_entry || record->time_us != MEASUREOUT_KIT_TIME_US) return false;
    memcpy(&source, record->bytes, sizeof source);
    if (source.source != MEASUREOUT_KIT_SOURCE || source.machine != 3u || source.starts != 9u || source.version[31] != 8u) return false;
    return source.label_bytes == 4u && memcmp(record->bytes + sizeof source, "shop", 4) == 0;
}

static bool is_the_next_step(measureout_kit *kit, const measureframe_record *record) {
    measure_step step;
    if (record->entry != &measure_step_entry) return false;
    memcpy(&step, record->bytes, sizeof step);
    kit->arrived++;
    return step.seq == kit->arrived + kit->dropped && record->time_us == (int64_t)step.seq;
}

static bool is_the_hole(measureout_kit *kit, const measureframe_record *record) {
    measure_lost lost;
    memcpy(&lost, record->bytes, sizeof lost);
    kit->lost_records++;
    kit->dropped += lost.dropped;
    if (lost.source != MEASUREOUT_KIT_SOURCE || lost.stage != MEASURE_LOST_BY_SENDER || lost.total != kit->dropped) return false;
    return record->time_us == (int64_t)(kit->arrived + kit->dropped);
}

static bool is_right(measureout_kit *kit, uint32_t len) {
    measureframe_record record;
    if (measureframe_read(kit->piece, len, &record) != MEASUREFRAME_OK) return false;
    if (!kit->has_source) {
        kit->has_source = true;
        return is_the_source(&record);
    }
    return record.entry == &measure_lost_entry ? is_the_hole(kit, &record) : is_the_next_step(kit, &record);
}

void measureout_kit_take(measureout_kit *kit, const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        uint32_t length = 0;
        kit->piece[kit->held] = bytes[index];
        kit->held++;
        memcpy(&length, kit->piece, sizeof length);
        if (kit->held < MEASUREFRAME_HEAD_BYTES || (kit->held < length && kit->held < sizeof kit->piece)) continue;
        if (!is_right(kit, kit->held)) kit->wrong++;
        kit->held = 0;
    }
}

measureout_settings measureout_kit_settings(measureout_kit *kit, uint32_t buffer_bytes) {
    memset(kit, 0, sizeof *kit);
    kit->room = UINT64_MAX;
    kit->lives = UINT64_MAX;
    return (measureout_settings){
        .source = {.source = MEASUREOUT_KIT_SOURCE, .machine = 3, .starts = 9, .clock_us = 1, .version = {[31] = 8}},
        .program = {"shop", 4}, .time_us = MEASUREOUT_KIT_TIME_US, .buffer = kit->buffer, .buffer_bytes = buffer_bytes,
        .sys = &kit_sys, .sys_context = kit,
    };
}

bool measureout_kit_open(measureout_kit *kit, uint32_t buffer_bytes) {
    const measureout_settings settings = measureout_kit_settings(kit, buffer_bytes);
    return measureout_init(&kit->out, &settings);
}

void measureout_kit_say(measureout_kit *kit, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const measure_step step = {.source = MEASUREOUT_KIT_SOURCE, .system = 1, .seq = ++kit->said, .steps = 1};
        const measureframe_record record = {&measure_step_entry, (const unsigned char *)&step, (int64_t)step.seq, sizeof step};
        measureout_say(&kit->out, &record);
    }
}

void measureout_kit_turn(measureout_kit *kit, uint64_t now_ms) {
    kit->refusals = 0;
    measureout_turn(&kit->out, now_ms);
}

bool measureout_kit_is_exact(const measureout_kit *kit) {
    return kit->wrong == 0u && kit->held == 0u && kit->arrived + kit->dropped == kit->said && kit->dropped == kit->out.dropped_total;
}
