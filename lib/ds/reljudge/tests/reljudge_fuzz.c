#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/reljudge/reljudge.h"

enum { NUMBERS = 1, LETTER, LIST, NEWS, GAP, KINDS = 6, ROWS = 3, RECORDS = 3, ROOM = 40, FIELDS = 6, NUMBERS_BYTES = 24 };

typedef struct fuzz_record {
    uint8_t kind;
    uint8_t length;
    uint8_t broken_at;
    uint8_t broken_by;
    unsigned char bytes[ROOM];
} fuzz_record;

typedef struct fuzz_input {
    int64_t fee[2];
    int64_t price;
    int64_t low;
    int64_t high;
    uint8_t switches;
    uint8_t row_count;
    uint8_t count;
    uint8_t dropped;
    uint8_t swapped;
    uint8_t row_bytes[ROWS][8];
    fuzz_record records[RECORDS];
} fuzz_input;

typedef struct fuzz_side {
    unsigned char bytes[RECORDS][ROOM];
    reljudge_record records[RECORDS];
    uint32_t count;
} fuzz_side;

static const reljudge_field g_numbers[] = {
    {0, 8, RELJUDGE_SIGNED}, {8, 8, RELJUDGE_SIGNED}, {16, 2, RELJUDGE_UNSIGNED}, {18, 6, RELJUDGE_TEXT}};
static const reljudge_field g_letter[] = {{0, 2, RELJUDGE_PART}, {2, 1, RELJUDGE_PART}, {3, 1, RELJUDGE_BYTES}};
static const reljudge_field g_list[] = {
    {0, 1, RELJUDGE_UNSIGNED}, {0, 4, RELJUDGE_SIGNED}, {4, 1, RELJUDGE_UNSIGNED}, {5, 3, RELJUDGE_BYTES}};
static const reljudge_field g_gap[] = {{0, 4, RELJUDGE_UNSIGNED}, {5, 3, RELJUDGE_BYTES}};

static const reljudge_kind g_kinds[] = {
    {g_numbers, 4, NUMBERS_BYTES, 0, 0, RELJUDGE_NO_TAIL, NUMBERS, true},
    {g_letter, 3, 4, 0, 0, RELJUDGE_TEXT_TAIL, LETTER, true},
    {g_list, 1, 1, 3, 8, RELJUDGE_LIST_TAIL, LIST, true},
    {NULL, 0, 0, 0, 0, RELJUDGE_TEXT_TAIL, NEWS, false},
    {g_gap, 2, 8, 0, 0, RELJUDGE_NO_TAIL, GAP, true},
};

static fuzz_input g_input;
static fuzz_side g_before;
static fuzz_side g_after;
static reljudge_row g_rows[ROWS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static reljudge_place place_of(uint8_t byte) {
    return (reljudge_place){.field = byte % FIELDS, .question = NUMBERS, .in_question = byte / FIELDS % 2 == 1};
}

static reljudge_row row_of(uint32_t index) {
    const uint8_t *bytes = g_input.row_bytes[index];
    reljudge_row row = {.rule = bytes[0] % 4, .range = bytes[1] % 3, .low = g_input.low, .high = g_input.high};
    if (row.rule > RELJUDGE_OLD_CANNOT_READ) row.rule = RELJUDGE_CHANGE;
    row.base = place_of(bytes[2]);
    row.where[0] = (reljudge_condition){place_of(bytes[3]), bytes[4] % 4};
    row.conditions = bytes[5] % 3 == 0 ? bytes[5] / 3 % (RELJUDGE_CONDITIONS + 2) : 0;
    row.field = bytes[6] % FIELDS;
    row.kind = bytes[7] % KINDS;
    return row;
}

static uint32_t length_of(const fuzz_record *from) {
    static const uint8_t fitting[KINDS] = {4, NUMBERS_BYTES, 12, 17, 0, 8};
    return from->length >= 128 ? fitting[from->kind % KINDS] : from->length % (ROOM + 1u);
}

static void put(fuzz_side *side, const fuzz_record *from, bool broken) {
    uint32_t length = length_of(from);
    unsigned char *place = side->bytes[side->count] + (ROOM - length);
    if (length > 0) memcpy(place, from->bytes, length);
    if (broken && length > 0) place[from->broken_at % length] ^= from->broken_by;
    side->records[side->count] = (reljudge_record){place, length, from->kind % KINDS};
    side->count++;
}

static void fill(void) {
    uint32_t count = g_input.count % (RECORDS + 1u);
    uint32_t turn = g_input.swapped % 4u == 1 ? 1 : 0;
    g_before.count = g_after.count = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t other = (index ^ turn) < count ? index ^ turn : index;
        put(&g_before, &g_input.records[index], false);
        if (g_input.dropped % 8u != other + 1u) put(&g_after, &g_input.records[other], true);
    }
    if (g_input.dropped / 8u % 2u == 1) g_before.count = g_before.count == 0 ? 0 : g_before.count - 1;
}

static reljudge_side side_of(const fuzz_side *side) {
    return (reljudge_side){side->records, side->count};
}

static bool plain_equal(void) {
    if (g_before.count != g_after.count) return false;
    for (uint32_t index = 0; index < g_before.count; index++) {
        const reljudge_record *before = &g_before.records[index];
        const reljudge_record *after = &g_after.records[index];
        if (before->kind != after->kind || before->length != after->length) return false;
        if (before->length > 0 && memcmp(before->bytes, after->bytes, before->length) != 0) return false;
    }
    return true;
}

static reljudge_answer ask(uint32_t rows, reljudge_side before, reljudge_side after) {
    reljudge_book book = {g_kinds, g_rows, sizeof g_kinds / sizeof g_kinds[0], rows};
    reljudge_step step = {.before = before, .after = after};
    reljudge_answer answer;
    if (g_input.count >= 128) step.question = g_before.records[0];
    if (g_before.count == 0) step.question = (reljudge_record){0};
    answer = reljudge_judge(&book, &step);
    require((answer.verdict == RELJUDGE_SAME) == (answer.first.reason == RELJUDGE_NO_REASON));
    require((answer.verdict == RELJUDGE_WANTED) == (answer.shown != 0));
    require(answer.verdict != RELJUDGE_WRONG || answer.due == 0);
    require(rows != 0 || (answer.verdict != RELJUDGE_WANTED && answer.due == 0));
    return answer;
}

static void compare_sides(uint32_t rows) {
    reljudge_side before = side_of(&g_before);
    reljudge_side after = side_of(&g_after);
    bool equal = plain_equal();
    require(ask(rows, before, before).verdict == RELJUDGE_SAME);
    require(ask(rows, after, after).verdict == RELJUDGE_SAME);
    require((ask(rows, before, after).verdict == RELJUDGE_SAME) == equal);
    require((ask(rows, after, before).verdict == RELJUDGE_SAME) == equal);
}

static bool plain_at_most(__int128 units, __int128 shares) {
    if (shares >= 0) return units * RELJUDGE_WHOLE <= shares;
    return -shares < (1 - units) * RELJUDGE_WHOLE;
}

static bool plain_allows(bool share, __int128 difference) {
    __int128 first = (__int128)g_input.low * g_input.price;
    __int128 last = (__int128)g_input.high * g_input.price;
    __int128 kept = first;
    if (g_input.low > g_input.high) return false;
    if (!share) return difference >= g_input.low && difference <= g_input.high;
    if (g_input.price < 0) {
        first = last;
        last = kept;
    }
    return plain_at_most(-difference - 1, -first) && plain_at_most(difference - 1, last);
}

static void compare_fees(void) {
    unsigned char bytes[2][NUMBERS_BYTES] = {0};
    bool share = g_input.switches % 2 == 1;
    __int128 difference = (__int128)g_input.fee[1] - g_input.fee[0];
    reljudge_record before = {bytes[0], NUMBERS_BYTES, NUMBERS};
    reljudge_record after = {bytes[1], NUMBERS_BYTES, NUMBERS};
    reljudge_answer answer;
    for (uint32_t side = 0; side < 2; side++) {
        memcpy(&bytes[side][0], &g_input.fee[side], sizeof g_input.fee[side]);
        memcpy(&bytes[side][8], &g_input.price, sizeof g_input.price);
    }
    g_rows[0] = (reljudge_row){.range = share, .low = g_input.low, .high = g_input.high, .base = {.field = 1}, .kind = NUMBERS};
    answer = ask(1, (reljudge_side){&before, 1}, (reljudge_side){&after, 1});
    if (difference == 0) require(answer.verdict == RELJUDGE_SAME);
    else require((answer.verdict == RELJUDGE_WANTED) == plain_allows(share, difference));
    if (g_input.low <= g_input.high && answer.verdict != RELJUDGE_WRONG) require((answer.due == 0) == plain_allows(share, 0));
}

static void make_small(void) {
    if (g_input.switches / 2 % 2 == 0) return;
    g_input.low %= RELJUDGE_WHOLE;
    g_input.high %= RELJUDGE_WHOLE;
    g_input.price %= RELJUDGE_WHOLE;
    g_input.fee[0] %= RELJUDGE_WHOLE;
    g_input.fee[1] = g_input.fee[0] + g_input.fee[1] % RELJUDGE_WHOLE;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    if (size > 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    make_small();
    for (uint32_t index = 0; index < ROWS; index++) g_rows[index] = row_of(index);
    fill();
    compare_sides(g_input.row_count % (ROWS + 1u));
    compare_sides(0);
    compare_fees();
    return 0;
}
