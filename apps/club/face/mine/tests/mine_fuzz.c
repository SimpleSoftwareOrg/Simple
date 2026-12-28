#include "apps/club/face/mine/mine.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum {
    MINE_FUZZ_BYTES = 16384,
    MINE_FUZZ_ROWS_MAX = 48,
    MINE_FUZZ_FLAGS = 4,
    MINE_FUZZ_STEP = 6,
    MINE_FUZZ_NOTE_BITS = 3,
    MINE_FUZZ_MAX_LEN = 32,
    MINE_FUZZ_SHAPE_LEAD = 2,
    MINE_FUZZ_SHAPE_HEAD = 4,
    MINE_FUZZ_SHAPE_LATER = 5,
    MINE_FUZZ_KEY_ROW = 1
};

typedef struct mine_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t offset;
} mine_fuzz_cursor;

typedef struct mine_fuzz_input {
    const uint8_t *data;
    size_t size;
    uint32_t count;
    uint32_t rest;
} mine_fuzz_input;

typedef struct mine_fuzz_counts {
    uint32_t leads;
    uint32_t laters;
    uint32_t heads;
    uint32_t outers;
} mine_fuzz_counts;

static const rows_field mine_fuzz_lead_cols[] = {
    {.name = "id", .shape = MINE_FUZZ_SHAPE_LEAD, .key = MINE_FUZZ_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table mine_fuzz_lead_table = {.columns = mine_fuzz_lead_cols, .shape = MINE_FUZZ_SHAPE_LEAD, .column_count = 1};

static const rows_field mine_fuzz_head_cols[] = {
    {.name = "id", .shape = MINE_FUZZ_SHAPE_HEAD, .key = MINE_FUZZ_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table mine_fuzz_head_table = {.columns = mine_fuzz_head_cols, .shape = MINE_FUZZ_SHAPE_HEAD, .column_count = 1};

static const rows_field mine_fuzz_later_cols[] = {
    {.name = "id", .shape = MINE_FUZZ_SHAPE_LATER, .key = MINE_FUZZ_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table mine_fuzz_later_table = {.columns = mine_fuzz_later_cols, .shape = MINE_FUZZ_SHAPE_LATER, .column_count = 1};

static unsigned char mine_fuzz_source[MINE_FUZZ_BYTES];
static unsigned char mine_fuzz_joined[MINE_FUZZ_BYTES];
static const char *const mine_fuzz_states[MINE_FUZZ_FLAGS] = {"planned", "cancelled", "gone", "other"};

static void mine_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t mine_fuzz_byte(mine_fuzz_cursor *cursor) {
    if (cursor->offset >= cursor->size) return 0;
    return cursor->data[cursor->offset++];
}

static uint32_t mine_fuzz_span(mine_fuzz_cursor *cursor) {
    return (uint32_t)(mine_fuzz_byte(cursor) % MINE_FUZZ_MAX_LEN);
}

static core_str_t mine_fuzz_text(mine_fuzz_cursor *cursor, char room[MINE_FUZZ_MAX_LEN], uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        uint8_t byte = mine_fuzz_byte(cursor);
        room[index] = (char)(byte == 0 ? 'x' : byte);
    }
    return (core_str_t){.ptr = room, .len = length};
}

static void mine_fuzz_write_notes(rows *builder, mine_fuzz_cursor *cursor, uint8_t flags) {
    char room[MINE_FUZZ_MAX_LEN];
    uint32_t notes = (uint32_t)(flags & MINE_FUZZ_NOTE_BITS);
    for (uint32_t index = 0; index < notes; index++) {
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
        rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    }
}

static void mine_fuzz_write_one(rows *builder, mine_fuzz_cursor *cursor) {
    char room[MINE_FUZZ_MAX_LEN];
    uint8_t flags = mine_fuzz_byte(cursor);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    rows_text_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    if ((flags & 0x10u) != 0u) {
        rows_text_data(builder, VIEW_SHIFTS_KEY_TO, mine_fuzz_text(cursor, room, mine_fuzz_span(cursor)));
    }
    if ((flags & 0x20u) != 0u) {
        const char *state = mine_fuzz_states[(flags >> MINE_FUZZ_STEP) % MINE_FUZZ_FLAGS];
        rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr(state));
    }
    mine_fuzz_write_notes(builder, cursor, flags);
}

static void mine_fuzz_fill_source(rows *builder, const void *subject) {
    const mine_fuzz_input *input = subject;
    mine_fuzz_cursor cursor = {.data = input->data, .size = input->size, .offset = 2};
    for (uint32_t index = 0; index < input->count; index++) mine_fuzz_write_one(builder, &cursor);
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, input->rest);
}

static void mine_fuzz_join(rows *builder, const void *subject) {
    mine_fill(builder, subject);
}

static uint32_t mine_fuzz_count_rows(const rows_data *data) {
    rows_place row = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &row)) count++;
    return count;
}

static uint32_t mine_fuzz_count_sub(const rows_data *joined, rows_place outer, const rows_table *table) {
    rows_data inner = {0};
    if (outer.end <= outer.start || outer.end > joined->bytes) return 0;
    if (!rows_data_open(&inner, joined->tail + outer.start, outer.end - outer.start, table)) return 0;
    return mine_fuzz_count_rows(&inner);
}

static void mine_fuzz_check(const rows_data *source, const rows_data *joined, uint64_t expected_rest) {
    mine_fuzz_counts counts = {0};
    rows_place outer = {0};
    uint32_t input_count = mine_fuzz_count_rows(source);
    while (rows_data_next(joined, &outer)) {
        counts.outers++;
        counts.leads += mine_fuzz_count_sub(joined, outer, &mine_fuzz_lead_table);
        counts.heads += mine_fuzz_count_sub(joined, outer, &mine_fuzz_head_table);
        counts.laters += mine_fuzz_count_sub(joined, outer, &mine_fuzz_later_table);
    }
    uint64_t got_rest = rows_data_rest(joined, (rows_place){.end = joined->bytes}, mine_table.shape);
    mine_fuzz_require(counts.leads <= 1u && counts.heads <= 1u && counts.outers <= 2u && counts.laters <= 20u);
    mine_fuzz_require(got_rest >= expected_rest);
    mine_fuzz_require(counts.leads + counts.laters + (got_rest - expected_rest) == input_count);
}

static void mine_fuzz_run_raw(const uint8_t *data, size_t size) {
    rows_data source = {0};
    rows_data joined = {0};
    uint32_t bytes = 0;
    size_t clipped = size < MINE_FUZZ_BYTES ? size : MINE_FUZZ_BYTES;
    if (!rows_data_open(&source, data, (uint32_t)clipped, &view_shifts_mine_table)) return;
    rows_reply reply = {.fill = mine_fuzz_join, .subject = &source};
    if (!rows_collect(&reply, mine_fuzz_joined, sizeof mine_fuzz_joined, &bytes)) return;
    mine_fuzz_require(rows_data_open(&joined, mine_fuzz_joined, bytes, &mine_table));
    uint64_t rest = rows_data_rest(&source, (rows_place){.end = source.bytes}, source.table->shape);
    mine_fuzz_check(&source, &joined, rest);
}

static void mine_fuzz_run_structured(const uint8_t *data, size_t size) {
    rows_data source = {0};
    rows_data joined = {0};
    uint32_t source_bytes = 0;
    uint32_t joined_bytes = 0;
    mine_fuzz_input input = {
        .data = data, .size = size, .count = (uint32_t)(data[0] % MINE_FUZZ_ROWS_MAX), .rest = data[1]};
    rows_reply given = {.fill = mine_fuzz_fill_source, .subject = &input};
    if (!rows_collect(&given, mine_fuzz_source, sizeof mine_fuzz_source, &source_bytes)) return;
    if (!rows_data_open(&source, mine_fuzz_source, source_bytes, &view_shifts_mine_table)) return;
    rows_reply reply = {.fill = mine_fuzz_join, .subject = &source};
    if (!rows_collect(&reply, mine_fuzz_joined, sizeof mine_fuzz_joined, &joined_bytes)) return;
    mine_fuzz_require(rows_data_open(&joined, mine_fuzz_joined, joined_bytes, &mine_table));
    mine_fuzz_check(&source, &joined, input.rest);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if ((data[0] & 0x80u) != 0u) {
        mine_fuzz_run_raw(data + 1, size - 1);
        return 0;
    }
    mine_fuzz_run_structured(data, size);
    return 0;
}
