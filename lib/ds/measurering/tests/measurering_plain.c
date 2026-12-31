#include "lib/ds/measurering/tests/measurering_plain.h"
#include "lib/sim/testfit/testfit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { UNTOUCHED = 0xA5 };

bool measurering_plain_begin(measurering_plain *plain, uint32_t size) {
    memset(plain->storage, UNTOUCHED, sizeof plain->storage);
    plain->size = size;
    plain->count = 0;
    plain->gone = 0;
    plain->awaited = 1;
    return measurering_init(&plain->ring, plain->storage, size) && measurering_after(&plain->ring, 0, &plain->reader) == MEASURERING_END;
}

bool measurering_plain_add(measurering_plain *plain, const measurering_plain_row *row) {
    measurering_record record = {.time_ms = row->time_ms, .bytes = plain->bytes, .kind = row->kind, .count = row->count};
    if (plain->count == MEASURERING_PLAIN_ROWS) return false;
    for (uint32_t index = 0; index < row->count; index++) plain->bytes[index] = testfit_low_u8(row->first + index);
    plain->rows[plain->count] = *row;
    plain->count++;
    return measurering_add(&plain->ring, &record) == plain->count;
}

static uint64_t kept_from(const measurering_plain *plain) {
    uint64_t kept = plain->count + 1;
    uint64_t used = 0;
    while (kept > 1) {
        used += UINT64_C(0) + MEASURERING_HEAD_BYTES + plain->rows[kept - 2].count;
        if (used > plain->size) break;
        kept--;
    }
    return kept;
}

static bool is_row(const measurering_record *record, const measurering_plain_row *row) {
    if (record->time_ms != row->time_ms || record->kind != row->kind || record->count != row->count) return false;
    for (uint32_t index = 0; index < row->count; index++) {
        if (record->bytes[index] != ((row->first + index) & UINT8_MAX)) return false;
    }
    return true;
}

static bool gives(measurering_plain *plain, measurering_walk *walk, uint64_t number) {
    measurering_record record;
    if (measurering_next(&plain->ring, walk, plain->bytes, &record) != MEASURERING_FOUND) return false;
    return record.number == number && walk->number == number + 1 && walk->missed == 0 && is_row(&record, &plain->rows[number - 1]);
}

static bool gives_no_record(measurering_plain *plain, measurering_answer answer, uint64_t missed) {
    measurering_record record;
    bool same = measurering_next(&plain->ring, &plain->reader, plain->bytes, &record) == answer;
    return same && plain->reader.missed == missed && plain->reader.number == plain->awaited;
}

bool measurering_plain_read(measurering_plain *plain) {
    uint64_t kept = kept_from(plain);
    uint64_t missed = kept - plain->awaited;
    if (plain->awaited > plain->count) return gives_no_record(plain, MEASURERING_END, 0);
    if (plain->awaited < kept) {
        plain->awaited = kept;
        plain->gone++;
        return gives_no_record(plain, MEASURERING_GONE, missed);
    }
    plain->awaited++;
    return gives(plain, &plain->reader, plain->awaited - 1);
}

static measurering_answer first_answer(const measurering_plain *plain, uint64_t kept) {
    if (kept > 1) return MEASURERING_GONE;
    return plain->count == 0 ? MEASURERING_END : MEASURERING_FOUND;
}

static bool holds_all_kept(measurering_plain *plain, uint64_t kept) {
    measurering_walk walk;
    measurering_record record;
    if (measurering_after(&plain->ring, 0, &walk) != first_answer(plain, kept)) return false;
    for (uint64_t number = kept; number <= plain->count; number++) {
        if (!gives(plain, &walk, number)) return false;
    }
    return measurering_next(&plain->ring, &walk, plain->bytes, &record) == MEASURERING_END;
}

static bool is_guard_whole(const measurering_plain *plain) {
    for (uint32_t index = 0; index < MEASURERING_PLAIN_GUARD; index++) {
        if (plain->storage[plain->size + index] != UNTOUCHED) return false;
    }
    return true;
}

static bool is_since_right(measurering_plain *plain, uint64_t kept, int64_t time_ms) {
    measurering_walk walk;
    measurering_answer answer = measurering_since(&plain->ring, time_ms, &walk);
    uint64_t number = kept;
    while (number <= plain->count && plain->rows[number - 1].time_ms < time_ms) number++;
    if (walk.number != number || walk.missed != 0) return false;
    if (number > plain->count) return answer == MEASURERING_END && walk.place == plain->ring.end;
    return answer == MEASURERING_FOUND && gives(plain, &walk, number);
}

static bool is_at_end(const measurering_plain *plain, const measurering_walk *walk) {
    return walk->number == plain->count + 1 && walk->missed == 0 && walk->place == plain->ring.end;
}

static bool is_after_right(measurering_plain *plain, uint64_t kept, uint64_t number) {
    measurering_walk walk;
    measurering_answer answer = measurering_after(&plain->ring, number, &walk);
    if (number > plain->count) return answer == MEASURERING_NOT_GIVEN && is_at_end(plain, &walk);
    if (number == plain->count) return answer == MEASURERING_END && is_at_end(plain, &walk);
    if (number + 1 < kept) return answer == MEASURERING_GONE && walk.missed == kept - number - 1 && gives(plain, &walk, kept);
    return answer == MEASURERING_FOUND && walk.missed == 0 && gives(plain, &walk, number + 1);
}

bool measurering_plain_same(measurering_plain *plain, uint64_t number, int64_t time_ms) {
    uint64_t kept = kept_from(plain);
    return holds_all_kept(plain, kept) && is_guard_whole(plain) && is_since_right(plain, kept, time_ms) && is_after_right(plain, kept, number);
}
