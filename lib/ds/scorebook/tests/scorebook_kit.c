#include "lib/ds/scorebook/tests/scorebook_kit.h"

#include <string.h>

enum { GUARD_BYTE = 0xA5, ROWS = SCOREBOOK_KIT_CELLS + 2 };

static const int64_t g_day_us = 86400000000;

static scorebook_cell g_rows[ROWS];
static scorebook_cell g_kept[ROWS];
static uint32_t g_capacity;

void scorebook_kit_begin(uint32_t capacity) {
    memset(g_rows, GUARD_BYTE, sizeof g_rows);
    memset(g_rows + 1, 0, capacity * sizeof g_rows[0]);
    g_capacity = capacity;
}

int64_t scorebook_kit_day(int64_t day) {
    return day * g_day_us;
}

scorebook_key scorebook_kit_key(uint32_t model) {
    return (scorebook_key){.job = SCOREBOOK_KIT_JOB, .work_class = SCOREBOOK_KIT_CLASS, .model = model};
}

scorebook_fact scorebook_kit_fact(scorebook_happened what, uint32_t model, uint64_t item, int64_t day) {
    return (scorebook_fact){.key = scorebook_kit_key(model), .what = what, .item = item, .at_us = scorebook_kit_day(day)};
}

scorebook_rc scorebook_kit_note(const scorebook_fact *fact) {
    return scorebook_note(g_rows + 1, g_capacity, fact);
}

scorebook_rc scorebook_kit_tell(scorebook_happened what, uint32_t model, uint64_t item, int64_t day) {
    scorebook_fact fact = scorebook_kit_fact(what, model, item, day);
    return scorebook_kit_note(&fact);
}

bool scorebook_kit_tell_all(scorebook_happened what, uint32_t model, uint64_t last, int64_t day) {
    for (uint64_t item = 1; item <= last; item++) {
        scorebook_rc rc = scorebook_kit_tell(what, model, item, day);
        if (rc != SCOREBOOK_NOTED && rc != SCOREBOOK_NOTHING_NEW) return false;
    }
    return true;
}

bool scorebook_kit_fill(uint32_t model, uint64_t count, uint64_t hits) {
    for (uint64_t item = 1; item <= count; item++) {
        if (scorebook_kit_tell(SCOREBOOK_TRIED, model, item, 0) != SCOREBOOK_NOTED) return false;
        if (scorebook_kit_tell(item <= hits ? SCOREBOOK_CHECK_GREEN : SCOREBOOK_CHECK_RED, model, item, 0) != SCOREBOOK_NOTED) return false;
    }
    return true;
}

const scorebook_cell *scorebook_kit_cell(uint32_t model) {
    scorebook_key key = scorebook_kit_key(model);
    return scorebook_find(g_rows + 1, g_capacity, &key);
}

const scorebook_cell *scorebook_kit_at(uint32_t place) {
    return &g_rows[1 + place];
}

scorebook_share scorebook_kit_look(uint32_t model, scorebook_measure measure, int64_t day) {
    return scorebook_look(scorebook_kit_cell(model), measure, scorebook_kit_day(day));
}

scorebook_difference scorebook_kit_compare(uint32_t left, uint32_t right, scorebook_measure measure, int64_t day) {
    return scorebook_compare(scorebook_kit_cell(left), scorebook_kit_cell(right), measure, scorebook_kit_day(day));
}

scorebook_price scorebook_kit_expect(const scorebook_key *key) {
    return scorebook_expect(g_rows + 1, g_capacity, key);
}

void scorebook_kit_keep(void) {
    memcpy(g_kept, g_rows, sizeof g_kept);
}

bool scorebook_kit_same(void) {
    return memcmp(g_kept, g_rows, sizeof g_kept) == 0;
}

bool scorebook_kit_outside_untouched(void) {
    static scorebook_cell guard;
    memset(&guard, GUARD_BYTE, sizeof guard);
    for (uint32_t row = g_capacity + 1; row < ROWS; row++) {
        if (memcmp(&g_rows[row], &guard, sizeof guard) != 0) return false;
    }
    return memcmp(&g_rows[0], &guard, sizeof guard) == 0;
}
