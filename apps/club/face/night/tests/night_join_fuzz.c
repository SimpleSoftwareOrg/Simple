#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/night/night.h"
#include "lib/base/core/str.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { FUZZ_PLACE_BYTES = 65488 };

static unsigned char fuzz_cal[FUZZ_PLACE_BYTES];
static unsigned char fuzz_shifts[FUZZ_PLACE_BYTES];
static unsigned char fuzz_running[FUZZ_PLACE_BYTES];
static unsigned char fuzz_out[FUZZ_PLACE_BYTES];

typedef struct fuzz_cursor {
    const uint8_t *bytes;
    size_t length;
    size_t offset;
} fuzz_cursor;

static fuzz_cursor fuzz_state;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t fuzz_byte(fuzz_cursor *cursor) {
    if (cursor->offset >= cursor->length) return 0;
    uint8_t value = cursor->bytes[cursor->offset];
    cursor->offset += 1;
    return value;
}

static uint32_t fuzz_slice(fuzz_cursor *cursor, unsigned char *dest, uint32_t limit) {
    uint32_t want = ((uint32_t)fuzz_byte(cursor) << 8u) | fuzz_byte(cursor);
    if (want > limit) want = limit;
    if (want > cursor->length - cursor->offset) want = (uint32_t)(cursor->length - cursor->offset);
    if (want > 0) memcpy(dest, cursor->bytes + cursor->offset, want);
    cursor->offset += want;
    return want;
}

static void fuzz_put_token(rows *builder, uint8_t key, uint8_t pick) {
    static const char *const words[4] = {"", "ev-1", "gone", "Title"};
    if (pick == 0) rows_text_data(builder, key, core_str_from_cstr(words[0]));
    else if (pick < 3) rows_text_data(builder, key, core_str_from_cstr(words[pick]));
    else if (pick == 3) rows_text_data(builder, key, core_str_from_cstr(words[3]));
    else rows_unsigned_data(builder, key, pick);
}

static void fuzz_fill_cal(rows *builder, const void *subject) {
    uint8_t events = (uint8_t)(fuzz_byte(&fuzz_state) % 6);
    (void)subject;
    if ((fuzz_byte(&fuzz_state) & 1u) != 0) {
        rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_NIGHT, (uint8_t)(fuzz_byte(&fuzz_state) % 6));
    }
    for (uint8_t index = 0; index < events; index++) {
        uint8_t tickets = (uint8_t)(fuzz_byte(&fuzz_state) % 4);
        rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_ROW, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_TITLE, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_OVER, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_LINE_UP, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_DRESS, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_BEGINNING, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        for (uint8_t ticket = 0; ticket < tickets; ticket++) {
            rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_TICKET);
            fuzz_put_token(builder, CALENDAR_VIEW_KEY_ROW, (uint8_t)(fuzz_byte(&fuzz_state) % 4));
            fuzz_put_token(builder, CALENDAR_VIEW_KEY_NAME, (uint8_t)(fuzz_byte(&fuzz_state) % 4));
            fuzz_put_token(builder, CALENDAR_VIEW_KEY_PRICE_WORDS, (uint8_t)(fuzz_byte(&fuzz_state) % 4));
        }
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, fuzz_byte(&fuzz_state) % 3);
}

static void fuzz_fill_running(rows *builder, const void *subject) {
    uint8_t count = (uint8_t)(fuzz_byte(&fuzz_state) % 4);
    (void)subject;
    for (uint8_t index = 0; index < count; index++) {
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_EVENT, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_TITLE, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE,
                       core_str_from_cstr((fuzz_byte(&fuzz_state) & 1u) != 0 ? "open" : "sold_out"));
        fuzz_put_token(builder, CALENDAR_VIEW_KEY_NIGHT, (uint8_t)(fuzz_byte(&fuzz_state) % 6));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_END, fuzz_byte(&fuzz_state) % 1440);
    }
}

static void fuzz_fill_shifts(rows *builder, const void *subject) {
    uint8_t count = (uint8_t)(fuzz_byte(&fuzz_state) % 8);
    (void)subject;
    for (uint8_t index = 0; index < count; index++) {
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
        fuzz_put_token(builder, VIEW_SHIFTS_KEY_ROW, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, VIEW_SHIFTS_KEY_EVENT, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, VIEW_SHIFTS_KEY_TITLE, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        fuzz_put_token(builder, VIEW_SHIFTS_KEY_STATE, (uint8_t)(fuzz_byte(&fuzz_state) % 5));
        if ((fuzz_byte(&fuzz_state) & 1u) != 0) {
            fuzz_put_token(builder, VIEW_SHIFTS_KEY_NIGHT, (uint8_t)(fuzz_byte(&fuzz_state) % 6));
        }
    }
}

static void fuzz_check_trouble_before(const rows_data *inner, rows_place current, core_str_t text) {
    rows_place prior = {0};
    char digits[ROWS_DIGITS_BYTES];
    while (rows_data_next(inner, &prior) && prior.start < current.start) {
        core_str_t other = rows_data_text(inner, prior, core_str_from_cstr("text"), digits);
        if (other.len == text.len && (text.len == 0 || memcmp(other.ptr, text.ptr, text.len) == 0)) {
            fuzz_require(false);
        }
    }
}

static void fuzz_check_unique_troubles(const rows_data *data, rows_place root) {
    static const rows_field trouble_col[1] = {
        {.name = "text", .shape = 3, .key = 9, .kind = ROWS_COLUMN_WORDS},
    };
    static const rows_table trouble_tbl = {.columns = trouble_col, .shape = 3, .column_count = 1};
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, data->tail + root.start, root.end - root.start, &trouble_tbl)) return;
    while (rows_data_next(&inner, &place)) {
        core_str_t text = rows_data_text(&inner, place, core_str_from_cstr("text"), digits);
        fuzz_check_trouble_before(&inner, place, text);
    }
}

static void fuzz_check_lead(const rows_data *data, rows_place root, bool one_night) {
    static const rows_field lead_cols[1] = {
        {.name = "id", .shape = 13, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    };
    static const rows_table lead_tbl = {.columns = lead_cols, .shape = 13, .column_count = 1};
    rows_data inner;
    rows_place place = {0};
    uint32_t count = 0;
    if (!rows_data_open(&inner, data->tail + root.start, root.end - root.start, &lead_tbl)) return;
    while (rows_data_next(&inner, &place)) count += 1;
    fuzz_require(count <= 1);
    if (one_night) fuzz_require(count == 0);
}

static void fuzz_verify_out(uint32_t bytes, bool one_night) {
    rows_data data;
    rows_place root = {0};
    rows_place found = {0};
    uint32_t outer = 0;
    const rows_table *table = one_night ? &night_plan_table : &night_table;
    fuzz_require(rows_data_open(&data, fuzz_out, bytes, table));
    fuzz_require(!rows_data_unnamed(&data, &found));
    while (rows_data_next(&data, &root)) {
        outer += 1;
        fuzz_check_unique_troubles(&data, root);
        fuzz_check_lead(&data, root, one_night);
    }
    fuzz_require(outer == 1);
}

static int64_t fuzz_read_i64(fuzz_cursor *cursor) {
    uint64_t value = 0;
    for (uint32_t shift = 0; shift < 64u; shift += 8u) {
        value |= (uint64_t)fuzz_byte(cursor) << shift;
    }
    return (int64_t)value;
}

static void fuzz_run_pair(uint32_t cal_bytes, uint32_t shift_bytes, uint32_t running_bytes, uint8_t flags) {
    rows_data cal_data;
    rows_data shift_data;
    rows_data run_data;
    uint32_t out_bytes = 0;
    int64_t lead_now = fuzz_read_i64(&fuzz_state);
    bool cal_ok = rows_data_open(&cal_data, fuzz_cal, cal_bytes, &calendar_view_night_table);
    bool shift_ok = rows_data_open(&shift_data, fuzz_shifts, shift_bytes, &view_shifts_mine_table);
    bool run_ok = rows_data_open(&run_data, fuzz_running, running_bytes, &calendar_view_upcoming_table);
    night_ask ask = {
        .calendar = cal_ok ? &cal_data : NULL,
        .shifts = shift_ok ? &shift_data : NULL,
        .running = run_ok ? &run_data : NULL,
        .lead_now_utc = lead_now,
        .calendar_state = (uint8_t)(flags & 3u),
        .shifts_state = (uint8_t)((flags >> 2u) & 3u),
        .running_state = (uint8_t)((flags >> 5u) & 3u),
        .one_night = (flags & 16u) != 0,
        .has_lead_now = (flags & 128u) != 0,
    };
    if (!night_join(&ask, fuzz_out, sizeof fuzz_out, &out_bytes)) {
        fuzz_require(out_bytes == 0);
        return;
    }
    fuzz_verify_out(out_bytes, ask.one_night);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t mode = 0;
    uint8_t flags = 0;
    uint32_t cal_bytes = 0;
    uint32_t shift_bytes = 0;
    uint32_t running_bytes = 0;
    fuzz_state = (fuzz_cursor){.bytes = data, .length = size, .offset = 0};
    mode = fuzz_byte(&fuzz_state);
    flags = fuzz_byte(&fuzz_state);
    if ((mode & 1u) == 0) {
        cal_bytes = fuzz_slice(&fuzz_state, fuzz_cal, sizeof fuzz_cal);
        shift_bytes = fuzz_slice(&fuzz_state, fuzz_shifts, sizeof fuzz_shifts);
        running_bytes = fuzz_slice(&fuzz_state, fuzz_running, sizeof fuzz_running);
    } else {
        rows_reply cal_reply = {.fill = fuzz_fill_cal};
        rows_reply shift_reply = {.fill = fuzz_fill_shifts};
        rows_reply run_reply = {.fill = fuzz_fill_running};
        (void)rows_collect(&cal_reply, fuzz_cal, sizeof fuzz_cal, &cal_bytes);
        (void)rows_collect(&shift_reply, fuzz_shifts, sizeof fuzz_shifts, &shift_bytes);
        (void)rows_collect(&run_reply, fuzz_running, sizeof fuzz_running, &running_bytes);
    }
    fuzz_run_pair(cal_bytes, shift_bytes, running_bytes, flags);
    return 0;
}
