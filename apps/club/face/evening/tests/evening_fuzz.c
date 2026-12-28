#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "apps/club/face/evening/evening.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { EVENING_FUZZ_BYTES = 8192 };

static unsigned char evening_fuzz_out[EVENING_FUZZ_BYTES];

static const rows_field evening_fuzz_cal_cols[] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table evening_fuzz_cal_table = {.columns = evening_fuzz_cal_cols, .shape = CALENDAR_VIEW_SHAPE_NIGHT, .column_count = 1};
static const rows_field evening_fuzz_shift_cols[] = {
    {.name = "id", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "work_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_WORK_WORDS, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table evening_fuzz_shift_table = {.columns = evening_fuzz_shift_cols, .shape = VIEW_SHIFTS_SHAPE_MINE, .column_count = 3};

static void evening_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void evening_fuzz_fill(rows *builder, const void *subject) {
    const evening_events_ask *ask = subject;
    rows_begin(builder, EVENING_SHAPE_NIGHT);
    rows_text_data(builder, EVENING_KEY_ROW, core_str_from_cstr("night"));
    evening_emit_events(builder, ask);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4 || size > EVENING_FUZZ_BYTES) return 0;
    uint32_t split = (uint32_t)((size_t)data[0] * (size - 4)) / 256u;
    uint8_t flags = data[1];
    int32_t shown = 20000 + (int32_t)data[2] * 4;
    int32_t today = 20000 + (int32_t)data[3] * 4;
    rows_data cal_data;
    rows_data shift_data;
    rows_place root = {0};
    if (!rows_data_open(&cal_data, data + 4, split, &evening_fuzz_cal_table) || !rows_data_next(&cal_data, &root)) return 0;
    bool has_shifts = (flags & 1u) != 0 && rows_data_open(&shift_data, data + 4 + split, (uint32_t)(size - 4 - split), &evening_fuzz_shift_table);
    evening_events_ask ask = {.cal_data = &cal_data, .shift_data = has_shifts ? &shift_data : NULL, .cal_root = root,
                              .event_first_bits = UINT64_MAX, .shift_here_bits = has_shifts ? UINT64_MAX : 0u,
                              .shown_night = shown, .today = today, .has_night = (flags & 2u) != 0, .has_today = (flags & 4u) != 0,
                              .has_shifts = has_shifts};
    rows_reply reply = {.fill = evening_fuzz_fill, .subject = &ask};
    uint32_t written = 0;
    if (!rows_collect(&reply, evening_fuzz_out, sizeof evening_fuzz_out, &written)) return 0;
    rows_data out_data;
    rows_place out_root = {0};
    evening_fuzz_require(rows_data_open(&out_data, evening_fuzz_out, written, &evening_plan_table));
    evening_fuzz_require(rows_data_next(&out_data, &out_root));
    return 0;
}
