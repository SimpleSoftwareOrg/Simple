#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/pictures/sets/catalog/sets_subject.h"
#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

enum { CHECK_DAY_FIRST = 10957, CHECK_DAY_LAST = 47481, CHECK_WEEK_DAYS = 7, CHECK_DAY_SECONDS = 86400 };

bool picture_book_filled(const uint8_t *bytes, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return true;
    }
    return false;
}

bool picture_book_same_hash(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, SETS_HASH_BYTES) == 0;
}

bool picture_book_size_valid(uint8_t size) {
    return size >= SETS_SIZE_LANDSCAPE && size <= SETS_SIZE_COVER;
}

bool picture_book_span_end(uint8_t kind, const uint8_t *subject, int64_t *end_s) {
    sets_span span;
    if (!sets_subject_read(kind, subject, &span)) return false;
    if (span.first_day < CHECK_DAY_FIRST || span.first_day > CHECK_DAY_LAST) return false;
    int32_t first_day = (int32_t)span.first_day;
    int32_t end_day = kind == SETS_SUBJECT_WEEK ? first_day + CHECK_WEEK_DAYS : eutime_month_next(first_day);
    *end_s = ((int64_t)end_day + 1) * CHECK_DAY_SECONDS;
    return true;
}

bool picture_book_subject_valid(uint8_t kind, const uint8_t *subject) {
    int64_t end_s = 0;
    if (kind == SETS_SUBJECT_NIGHT) return picture_book_filled(subject, SETS_SUBJECT_BYTES);
    return picture_book_span_end(kind, subject, &end_s);
}

static bool check_source(const sets_attached *event) {
    bool made_from = picture_book_filled(event->inputs, SETS_HASH_BYTES);
    if (event->source == SETS_SOURCE_OWN) return event->person != 0 && !made_from;
    return event->source == SETS_SOURCE_MADE && made_from;
}

static bool check_lengths_and_hashes(const sets_attached *event) {
    bool lengths = event->bytes >= 1 && event->bytes <= SETS_PICTURE_MAX && event->small_bytes >= 1 && event->small_bytes <= SETS_SMALL_MAX;
    return lengths && picture_book_filled(event->hash, SETS_HASH_BYTES) && picture_book_filled(event->small, SETS_HASH_BYTES);
}

bool picture_book_attached_valid(const sets_attached *event) {
    if (!picture_book_size_valid(event->size) || !picture_book_subject_valid(event->subject_kind, event->subject)) return false;
    return check_lengths_and_hashes(event) && check_source(event);
}

bool picture_book_record_valid(const sets_ok_record *record) {
    if (!picture_book_subject_valid(record->subject_kind, record->subject)) return false;
    if (record->size_count < 1 || record->size_count > SETS_OK_SIZES_MAX) return false;
    for (uint32_t index = 0; index < record->size_count; index++) {
        if (!picture_book_size_valid(record->sizes[index])) return false;
    }
    return true;
}

bool picture_book_ok_valid(const sets_ok_given *event, ev_bytes tail) {
    if (event->person == 0 || event->set_count < 1 || event->set_count > SETS_OK_SETS_MAX) return false;
    if (tail.len != event->set_count * sizeof(sets_ok_record)) return false;
    for (uint32_t index = 0; index < event->set_count; index++) {
        sets_ok_record record;
        memcpy(&record, tail.bytes + index * sizeof record, sizeof record);
        if (!picture_book_record_valid(&record)) return false;
    }
    return true;
}
