#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/month/tests/month_kit.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum { MONTH_FUZZ_BYTES = 65488, MONTH_FUZZ_LINKS = 4 };

typedef struct month_fuzz_cursor {
    const uint8_t *bytes;
    size_t length;
    size_t offset;
} month_fuzz_cursor;

static const char *const month_fuzz_links[MONTH_FUZZ_LINKS] = {
    "", "night:2027-01-10", "night:2027-01-16", "night:2027-01-22",
};


static unsigned char month_fuzz_coming[MONTH_FUZZ_BYTES];
static unsigned char month_fuzz_past[MONTH_FUZZ_BYTES];
static unsigned char month_fuzz_due[MONTH_FUZZ_BYTES];
static unsigned char month_fuzz_out[MONTH_FUZZ_BYTES];
static month_fuzz_cursor month_fuzz_state;

static void month_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t month_fuzz_byte(void) {
    if (month_fuzz_state.offset >= month_fuzz_state.length) return 0;
    return month_fuzz_state.bytes[month_fuzz_state.offset++];
}

static uint32_t month_fuzz_slice(unsigned char *dest) {
    uint32_t want = ((uint32_t)month_fuzz_byte() << 8u) | month_fuzz_byte();
    if (want > MONTH_FUZZ_BYTES) want = MONTH_FUZZ_BYTES;
    if (want > month_fuzz_state.length - month_fuzz_state.offset) {
        want = (uint32_t)(month_fuzz_state.length - month_fuzz_state.offset);
    }
    if (want > 0) memcpy(dest, month_fuzz_state.bytes + month_fuzz_state.offset, want);
    month_fuzz_state.offset += want;
    return want;
}

static void month_fuzz_fill_source(rows *builder, const void *subject) {
    static const char *const ids[5] = {"", "e1", "e2", "e3", "e4"};
    static const char *const titles[4] = {"", "Alpha", "Beta", "since 22:00"};
    static const char *const states[5] = {"open", "cancelled", "draft", "hidden", "sold_out"};
    static const int32_t days[6] = {0, 20828, 20834, 20840, WORDS_LAST_DAY, WORDS_LAST_DAY + 1};
    uint8_t count = (uint8_t)(month_fuzz_byte() % 45u);
    (void)subject;
    for (uint8_t index = 0; index < count; index++) {
        uint8_t pick = month_fuzz_byte();
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(ids[pick % 5u]));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(titles[(pick >> 2u) % 4u]));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(states[month_fuzz_byte() % 5u]));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_START_AT, (pick & 1u) != 0 ? INT64_MIN : 1800123600);
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO_NIGHT, core_str_from_cstr(month_fuzz_links[month_fuzz_byte() % MONTH_FUZZ_LINKS]));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, days[month_fuzz_byte() % 6u]);
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, month_fuzz_byte() % 3u);
}

static bool month_fuzz_link_known(core_str_t link) {
    for (uint32_t index = 1u; index < MONTH_FUZZ_LINKS; index++) {
        if (core_str_eq(link, core_str_from_cstr(month_fuzz_links[index]))) return true;
    }
    return false;
}

static uint64_t month_fuzz_day(const rows_data *entries, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    uint64_t day = 0;
    month_fuzz_require(core_parse_u64(rows_data_text(entries, place, core_str_from_cstr("night_day"), digits), &day));
    return day;
}

static void month_fuzz_check_entries(const rows_data *entries, bool structured) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint64_t last_day = 0;
    while (rows_data_next(entries, &place)) {
        uint64_t day = month_fuzz_day(entries, place);
        month_fuzz_require(last_day <= day);
        last_day = day;
        if (!structured) continue;
        month_fuzz_require(month_fuzz_link_known(rows_data_text(entries, place, core_str_from_cstr("to_night"), digits)));
    }
}

static void month_fuzz_check_out(uint32_t bytes, bool structured) {
    static const char *const lists[2] = {"entries", "later"};
    rows_data out_data = {0};
    rows_place root = {0};
    rows_place found = {0};
    uint32_t outer = 0;
    month_fuzz_require(rows_data_open(&out_data, month_fuzz_out, bytes, &month_table));
    month_fuzz_require(!rows_data_unnamed(&out_data, &found));
    while (rows_data_next(&out_data, &root)) {
        outer += 1u;
        for (uint32_t index = 0; index < 2u; index++) {
            rows_table table = month_kit_list(lists[index]);
            rows_data entries = {0};
            if (!rows_data_open(&entries, out_data.tail + root.start, root.end - root.start, &table)) continue;
            month_fuzz_check_entries(&entries, structured);
        }
    }
    month_fuzz_require(outer == 1u);
}

static void month_fuzz_fill_due(rows *builder, const void *subject) {
    static const char *const ids[5] = {"", "e1", "e2", "e3", "e4"};
    uint8_t count = (uint8_t)(month_fuzz_byte() % 45u);
    (void)subject;
    for (uint8_t index = 0; index < count; index++) {
        uint8_t pick = month_fuzz_byte();
        rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(ids[pick % 5u]));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, (20828u + (pick >> 3u)));
    }
}

static void month_fuzz_load(bool structured, uint32_t *coming_bytes, uint32_t *past_bytes, uint32_t *due_bytes) {
    if (structured) {
        rows_reply reply = {.fill = month_fuzz_fill_source};
        rows_reply due_reply = {.fill = month_fuzz_fill_due};
        (void)rows_collect(&reply, month_fuzz_coming, sizeof month_fuzz_coming, coming_bytes);
        (void)rows_collect(&reply, month_fuzz_past, sizeof month_fuzz_past, past_bytes);
        (void)rows_collect(&due_reply, month_fuzz_due, sizeof month_fuzz_due, due_bytes);
        return;
    }
    *coming_bytes = month_fuzz_slice(month_fuzz_coming);
    *past_bytes = month_fuzz_slice(month_fuzz_past);
    *due_bytes = month_fuzz_slice(month_fuzz_due);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t coming_bytes = 0;
    uint32_t past_bytes = 0;
    uint32_t due_bytes = 0;
    uint32_t out_bytes = 0;
    rows_data coming_data = {0};
    rows_data past_data = {0};
    rows_data due_data = {0};
    month_fuzz_state = (month_fuzz_cursor){.bytes = data, .length = size, .offset = 0};
    uint8_t mode = month_fuzz_byte();
    uint8_t flags = month_fuzz_byte();
    bool structured = (mode & 1u) != 0;
    month_fuzz_load(structured, &coming_bytes, &past_bytes, &due_bytes);
    bool coming_ok = rows_data_open(&coming_data, month_fuzz_coming, coming_bytes, &calendar_view_upcoming_table);
    bool past_ok = rows_data_open(&past_data, month_fuzz_past, past_bytes, &calendar_view_upcoming_table);
    bool due_ok = rows_data_open(&due_data, month_fuzz_due, due_bytes, &calendar_view_line_up_due_table);
    month_ask ask = {.coming = coming_ok ? &coming_data : NULL, .past = past_ok ? &past_data : NULL,
                     .due = due_ok ? &due_data : NULL, .now_utc = 1800123600,
                     .coming_state = (uint8_t)(flags & 3u), .past_state = (uint8_t)((flags >> 2u) & 3u),
                     .due_state = (uint8_t)((flags >> 4u) & 3u)};
    if (!month_join(&ask, month_fuzz_out, sizeof month_fuzz_out, &out_bytes)) {
        month_fuzz_require(out_bytes == 0);
        return 0;
    }
    month_fuzz_check_out(out_bytes, structured);
    return 0;
}
