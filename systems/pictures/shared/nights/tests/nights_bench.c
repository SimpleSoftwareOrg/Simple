#include "systems/pictures/shared/nights/tests/nights_bench.h"

#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { BENCH_SECOND_US = 1000000, BENCH_FILL = 0x3c, BENCH_PERSON = 7, BENCH_ROOM = 16384 };

static nights_state bench_state;
static int64_t bench_time_us;
static uint64_t bench_seq;
static _Alignas(8) unsigned char bench_payload[BENCH_ROOM];

void nights_bench_open(void) {
    memset(&bench_state, 0, sizeof bench_state);
    bench_seq = 0;
    nights_bench_day(100);
}

const nights_state *nights_bench_state(void) {
    return &bench_state;
}

const nights_book *nights_bench_book(void) {
    return &bench_state.book;
}

void nights_bench_day(int64_t day) {
    bench_time_us = day * NIGHTS_BENCH_DAY_S * BENCH_SECOND_US;
}

void nights_bench_time(int64_t time_us) {
    bench_time_us = time_us;
}

bool nights_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    const ev_selector *selector = &nights_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = ++bench_seq, .time_us = bench_time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind != kind || length < fold->least) continue;
        fold->fold(&bench_state.book, &head, payload);
        return true;
    }
    return false;
}

static void fold_or_stop(uint16_t kind, const void *payload, uint32_t length) {
    if (!nights_bench_fold(kind, payload, length)) abort();
}

void nights_bench_tick(int64_t day) {
    clock_tick tick = {.at_s = 0};
    int64_t kept = bench_time_us;
    nights_bench_day(day);
    fold_or_stop(SETS_CLOCK_TICK, &tick, sizeof tick);
    bench_time_us = kept;
}

void nights_bench_id(uint32_t night, uint8_t *event_id) {
    memset(event_id, BENCH_FILL, NIGHTS_ID_BYTES);
    memcpy(event_id, &night, sizeof night);
}

const nights_night *nights_bench_night(uint32_t night) {
    uint8_t event_id[NIGHTS_ID_BYTES];
    nights_bench_id(night, event_id);
    return nights_find(&bench_state.book, event_id);
}

void nights_bench_set(uint32_t night, int64_t start_s, int64_t end_s) {
    calendar_event_set event = {.start_utc = start_s, .end_utc = end_s, .brand = 1, .extra_brands = 2, .status = 3};
    nights_bench_id(night, event.event_id);
    fold_or_stop(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

void nights_bench_event(uint32_t night, int64_t end_day) {
    int64_t end_s = end_day * NIGHTS_BENCH_DAY_S;
    nights_bench_set(night, end_s - 21600, end_s);
}

static void bench_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, ev_bytes tail) {
    memcpy(bench_payload, fixed, fixed_bytes);
    if (tail.len > 0) memcpy(bench_payload + fixed_bytes, tail.bytes, tail.len);
    fold_or_stop(kind, bench_payload, fixed_bytes + tail.len);
}

void nights_bench_name_bytes(uint32_t night, const char *text, uint32_t length) {
    calendar_put_name event = {.text_bytes = testfit_u16(length)};
    nights_bench_id(night, event.event_id);
    bench_tail(PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, &event, sizeof event, (ev_bytes){.bytes = (const unsigned char *)text, .len = length});
}

void nights_bench_name(uint32_t night, const char *text) {
    size_t length = strlen(text);
    nights_bench_name_bytes(night, text, testfit_u32(length));
}

void nights_bench_lineup(uint32_t night, const char *text, uint32_t length) {
    calendar_event_content_set event = {.djs_bytes = testfit_u16(length)};
    nights_bench_id(night, event.event_id);
    bench_tail(PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET, &event, sizeof event, (ev_bytes){.bytes = (const unsigned char *)text, .len = length});
}

void nights_bench_series(uint32_t night, uint32_t series) {
    calendar_put_event_series event = {{0}, {0}};
    nights_bench_id(night, event.event_id);
    nights_bench_id(series, event.series_id);
    fold_or_stop(PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET, &event, sizeof event);
}

void nights_bench_images(uint32_t night, const char *const *variants, const char *url, uint8_t count) {
    static calendar_image_row rows[CALENDAR_IMAGES_MAX + 1];
    calendar_event_images_set event = {.count = count};
    nights_bench_id(night, event.event_id);
    memset(rows, 0, sizeof rows);
    for (uint32_t index = 0; index < count && index <= CALENDAR_IMAGES_MAX; index++) {
        rows[index].var_len = testfit_u8(strlen(variants[index]));
        rows[index].url_len = testfit_u16(strlen(url));
        memcpy(rows[index].variant, variants[index], rows[index].var_len);
        memcpy(rows[index].url, url, rows[index].url_len);
    }
    uint32_t each = sizeof rows[0];
    bench_tail(PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET, &event, sizeof event, (ev_bytes){.bytes = (const unsigned char *)rows, .len = count * each});
}

void nights_bench_remove(uint32_t night) {
    calendar_drop_event event = {{0}};
    nights_bench_id(night, event.event_id);
    fold_or_stop(PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED, &event, sizeof event);
}

bool nights_bench_hash(uint32_t night, uint8_t *facts) {
    return nights_facts(nights_bench_night(night), facts);
}

void nights_bench_ok(uint32_t night, const uint8_t *facts) {
    sets_ok_given event = {.number = 1, .person = BENCH_PERSON, .set_count = 1};
    sets_ok_record record = {.subject_kind = SETS_SUBJECT_NIGHT, .size_count = 1, .sizes = {SETS_SIZE_PORTRAIT}};
    nights_bench_id(night, record.subject);
    memcpy(record.facts, facts, sizeof record.facts);
    bench_tail(SETS_OK_GIVEN, &event, sizeof event, (ev_bytes){.bytes = (const unsigned char *)&record, .len = sizeof record});
}
