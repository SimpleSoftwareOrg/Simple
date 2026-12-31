#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { BENCH_PERSON = 7, BENCH_SECOND_US = 1000000, BENCH_FILL = 0x5a };

static picture_book_state bench_state;
static int64_t bench_time_us;
static uint64_t bench_seq;
static _Alignas(8) unsigned char bench_payload[16 + SETS_OK_SETS_MAX * SETS_OK_RECORD_BYTES];

void picture_book_bench_open(void) {
    memset(&bench_state, 0, sizeof bench_state);
    bench_seq = 0;
    picture_book_bench_day(100);
}

void picture_book_bench_load(const picture_book_state *state) {
    memcpy(&bench_state, state, sizeof bench_state);
}

const picture_book_state *picture_book_bench_state(void) {
    return &bench_state;
}

const picture_book_book *picture_book_bench_book(void) {
    return &bench_state.book;
}

void picture_book_bench_day(int64_t day) {
    bench_time_us = day * PICTURE_BOOK_BENCH_DAY_S * BENCH_SECOND_US;
}

void picture_book_bench_time(int64_t time_us) {
    bench_time_us = time_us;
}

bool picture_book_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    const ev_selector *selector = &picture_book_module.selectors[0];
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
    if (!picture_book_bench_fold(kind, payload, length)) abort();
}

void picture_book_bench_night(uint32_t night, uint8_t *subject) {
    memset(subject, BENCH_FILL, SETS_SUBJECT_BYTES);
    memcpy(subject, &night, sizeof night);
}

void picture_book_bench_hash(uint32_t seed, uint8_t *hash) {
    memset(hash, BENCH_FILL, SETS_HASH_BYTES);
    memcpy(hash, &seed, sizeof seed);
}

const picture_book_set *picture_book_bench_set(uint32_t night) {
    uint8_t subject[SETS_SUBJECT_BYTES];
    picture_book_bench_night(night, subject);
    return picture_book_find(&bench_state.book, SETS_SUBJECT_NIGHT, subject);
}

const picture_book_place *picture_book_bench_place(uint32_t night, uint8_t size) {
    return picture_book_place_of(picture_book_bench_set(night), size);
}

sets_attached picture_book_bench_own(uint32_t night, uint8_t size, uint32_t seed) {
    sets_attached event = {.person = BENCH_PERSON, .bytes = 1000 + seed, .small_bytes = 100, .subject_kind = SETS_SUBJECT_NIGHT,
                           .size = size, .source = SETS_SOURCE_OWN};
    picture_book_bench_night(night, event.subject);
    picture_book_bench_hash(seed, event.hash);
    picture_book_bench_hash(seed + 100000, event.small);
    return event;
}

void picture_book_bench_attached(const sets_attached *event) {
    fold_or_stop(SETS_ATTACHED, event, sizeof *event);
}

void picture_book_bench_bring(uint32_t night, uint8_t size, uint32_t seed) {
    sets_attached event = picture_book_bench_own(night, size, seed);
    picture_book_bench_attached(&event);
}

sets_ok_record picture_book_bench_record(uint32_t night, uint32_t facts) {
    sets_ok_record record = {.subject_kind = SETS_SUBJECT_NIGHT};
    picture_book_bench_night(night, record.subject);
    picture_book_bench_hash(facts, record.facts);
    return record;
}

void picture_book_bench_name(sets_ok_record *record, uint8_t size, uint32_t seed) {
    record->sizes[record->size_count] = size;
    picture_book_bench_hash(seed, record->hashes + (size_t)record->size_count * SETS_HASH_BYTES);
    record->size_count++;
}

void picture_book_bench_ok(uint32_t number, const sets_ok_record *records, uint8_t count) {
    sets_ok_given event = {.number = number, .person = BENCH_PERSON, .set_count = count};
    memcpy(bench_payload, &event, sizeof event);
    memcpy(bench_payload + sizeof event, records, count * sizeof *records);
    uint32_t fixed = sizeof event;
    uint32_t each = sizeof *records;
    fold_or_stop(SETS_OK_GIVEN, bench_payload, fixed + count * each);
}

void picture_book_bench_ok_one(uint32_t number, uint32_t night, uint8_t size, uint32_t seed) {
    sets_ok_record record = picture_book_bench_record(night, 1);
    picture_book_bench_name(&record, size, seed);
    picture_book_bench_ok(number, &record, 1);
}

void picture_book_bench_undo(uint32_t number) {
    sets_ok_taken_back event = {.number = number, .person = BENCH_PERSON};
    fold_or_stop(SETS_OK_TAKEN_BACK, &event, sizeof event);
}

void picture_book_bench_note(uint32_t night, const char *text) {
    size_t length = strlen(text);
    sets_note_set event = {.person = BENCH_PERSON, .text_bytes = testfit_u16(length), .subject_kind = SETS_SUBJECT_NIGHT};
    picture_book_bench_night(night, event.subject);
    memcpy(bench_payload, &event, sizeof event);
    memcpy(bench_payload + sizeof event, text, event.text_bytes);
    uint32_t fixed = sizeof event;
    fold_or_stop(SETS_NOTE_SET, bench_payload, fixed + event.text_bytes);
}

void picture_book_bench_waive(uint32_t night, uint8_t size, uint8_t waived) {
    sets_size_waived event = {.person = BENCH_PERSON, .subject_kind = SETS_SUBJECT_NIGHT, .size = size, .waived = waived};
    picture_book_bench_night(night, event.subject);
    fold_or_stop(SETS_SIZE_WAIVED, &event, sizeof event);
}

void picture_book_bench_event(uint32_t night, int64_t end_day) {
    int64_t end_s = end_day * PICTURE_BOOK_BENCH_DAY_S;
    calendar_event_set event = {.start_utc = end_s - 21600, .end_utc = end_s, .brand = 1};
    picture_book_bench_night(night, event.event_id);
    fold_or_stop(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}
