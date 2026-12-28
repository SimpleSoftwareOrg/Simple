#include <string.h>

#include "apps/club/face/month/month.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NEEDS_PLACE_BYTES = 65488, NEEDS_ROW_CAP = 64 };

typedef struct needs_row_spec {
    const char *event;
    const char *title;
    const char *start;
    const char *state;
    const char *state_words;
    const char *link;
    int32_t day;
    uint8_t reserved[4];
} needs_row_spec;

typedef struct needs_src_spec {
    const needs_row_spec *rows;
    uint32_t count;
} needs_src_spec;

typedef struct needs_due_row {
    const char *event_id;
    int32_t day;
    uint8_t reserved[4];
} needs_due_row;

typedef struct needs_due_spec {
    const needs_due_row *rows;
    uint32_t count;
} needs_due_spec;

typedef struct needs_entry_view {
    char entry_id[48];
    char state[64];
    char tone[16];
} needs_entry_view;

typedef struct needs_later_view {
    char entry_id[48];
    char miss[32];
    uint32_t miss_count;
} needs_later_view;

typedef struct needs_month_view {
    char need_text[48];
    uint32_t need_count;
    uint32_t entry_count;
    uint32_t later_count;
    needs_entry_view entries[NEEDS_ROW_CAP];
    needs_later_view later[NEEDS_ROW_CAP];
} needs_month_view;

static const rows_field needs_entry_fields[] = {
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "state", .shape = 2, .key = 9, .kind = ROWS_COLUMN_WORDS},
    {.name = "tone", .shape = 2, .key = 11, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table needs_entry_table = {.columns = needs_entry_fields, .shape = 2, .column_count = 3};

static const rows_field needs_need_fields[] = {
    {.name = "id", .shape = 6, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = 6, .key = 7, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table needs_need_table = {.columns = needs_need_fields, .shape = 6, .column_count = 2};

static const rows_field needs_after_fields[] = {
    {.name = "id", .shape = 4, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table needs_after_table = {.columns = needs_after_fields, .shape = 4, .column_count = 1};

static const rows_field needs_later_fields[] = {
    {.name = "id", .shape = 5, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "miss", .shape = 5, .key = 12, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table needs_later_table = {.columns = needs_later_fields, .shape = 5, .column_count = 2};

static unsigned char needs_coming_buf[NEEDS_PLACE_BYTES];
static unsigned char needs_past_buf[NEEDS_PLACE_BYTES];
static unsigned char needs_due_buf[NEEDS_PLACE_BYTES];
static unsigned char needs_out_buf[NEEDS_PLACE_BYTES];
static needs_month_view needs_view;

static int32_t needs_day(const char *iso) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(iso), &day)) return 0;
    return day;
}

static int64_t needs_utc(const char *iso, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(needs_day(iso), hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void needs_copy(char *dest, size_t capacity, core_str_t value) {
    size_t length = value.len < capacity - 1u ? value.len : capacity - 1u;
    if (length > 0u) memcpy(dest, value.ptr, length);
    dest[length] = '\0';
}

static void needs_put_upcoming(rows *builder, const void *subject) {
    const needs_src_spec *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        const needs_row_spec *item = &spec->rows[index];
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_str_from_cstr(item->start));
        rows_text_data(builder, CALENDAR_VIEW_KEY_END_WORDS,
                       core_str_from_cstr(item->state_words[0] != '\0' ? item->state_words : item->start));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(item->state));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr(item->state_words));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO, core_str_from_cstr(item->link));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)item->day);
    }
}

static void needs_put_due(rows *builder, const void *subject) {
    const needs_due_spec *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(spec->rows[index].event_id));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)spec->rows[index].day);
    }
}

static void needs_read_entries(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &needs_entry_table)) return;
    while (rows_data_next(&inner, &place) && needs_view.entry_count < NEEDS_ROW_CAP) {
        needs_entry_view *entry = &needs_view.entries[needs_view.entry_count++];
        needs_copy(entry->entry_id, sizeof entry->entry_id, rows_data_text(&inner, place, core_str_from_cstr("id"), digits));
        needs_copy(entry->state, sizeof entry->state, rows_data_text(&inner, place, core_str_from_cstr("state"), digits));
        needs_copy(entry->tone, sizeof entry->tone, rows_data_text(&inner, place, core_str_from_cstr("tone"), digits));
    }
}

static void needs_read_need(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &needs_need_table)) return;
    while (rows_data_next(&inner, &place)) {
        if (needs_view.need_count == 0u) {
            needs_copy(needs_view.need_text, sizeof needs_view.need_text,
                       rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
        }
        needs_view.need_count += 1u;
    }
}

static void needs_read_later(const rows_data *after, rows_place after_place) {
    rows_data later;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&later, after->tail + after_place.start, after_place.end - after_place.start, &needs_later_table)) return;
    while (rows_data_next(&later, &place) && needs_view.later_count < NEEDS_ROW_CAP) {
        needs_later_view *item = &needs_view.later[needs_view.later_count++];
        needs_copy(item->entry_id, sizeof item->entry_id, rows_data_text(&later, place, core_str_from_cstr("id"), digits));
        needs_copy(item->miss, sizeof item->miss, rows_data_text(&later, place, core_str_from_cstr("miss"), digits));
        item->miss_count = item->miss[0] != '\0' ? 1u : 0u;
    }
}

static void needs_read_after(const rows_data *outer, rows_place root) {
    rows_data after;
    rows_place place = {0};
    if (!rows_data_open(&after, outer->tail + root.start, root.end - root.start, &needs_after_table)) return;
    while (rows_data_next(&after, &place)) needs_read_later(&after, place);
}

static void needs_read_outer(const unsigned char *buf, uint32_t bytes) {
    rows_data out_data = {0};
    rows_place root = {0};
    if (!rows_data_open(&out_data, buf, bytes, &month_table)) return;
    while (rows_data_next(&out_data, &root)) {
        needs_read_need(&out_data, root);
        needs_read_entries(&out_data, root);
        needs_read_after(&out_data, root);
    }
}

static bool needs_open_upcoming(const needs_src_spec *spec, unsigned char *buf, rows_data *out_data) {
    uint32_t bytes = 0;
    if (!rows_collect(&(rows_reply){.fill = needs_put_upcoming, .subject = spec}, buf, NEEDS_PLACE_BYTES, &bytes)) return false;
    return rows_data_open(out_data, buf, bytes, &calendar_view_upcoming_table);
}

static bool needs_open_due(const needs_due_spec *due, rows_data *out_data) {
    uint32_t bytes = 0;
    if (due == NULL) return true;
    if (!rows_collect(&(rows_reply){.fill = needs_put_due, .subject = due}, needs_due_buf, NEEDS_PLACE_BYTES, &bytes)) return false;
    return rows_data_open(out_data, needs_due_buf, bytes, &calendar_view_line_up_due_table);
}

static bool needs_run(const needs_src_spec *coming, const needs_due_spec *due, uint8_t due_state, int64_t now_utc) {
    static rows_data coming_data;
    static rows_data past_data;
    static rows_data due_data;
    needs_src_spec empty = {0};
    uint32_t bytes = 0;
    memset(&needs_view, 0, sizeof needs_view);
    if (!needs_open_upcoming(coming, needs_coming_buf, &coming_data)) return false;
    if (!needs_open_upcoming(&empty, needs_past_buf, &past_data)) return false;
    if (!needs_open_due(due, &due_data)) return false;
    month_ask ask = {.coming = &coming_data, .past = &past_data, .due = due != NULL ? &due_data : NULL,
                     .now_utc = now_utc, .coming_state = MONTH_READ, .past_state = MONTH_READ, .due_state = due_state};
    if (!month_join(&ask, needs_out_buf, sizeof needs_out_buf, &bytes)) return false;
    needs_read_outer(needs_out_buf, bytes);
    return true;
}

static needs_row_spec needs_make(const char *event, const char *iso, const char *state, const char *words) {
    return (needs_row_spec){.event = event, .title = "Night", .start = "22:00", .state = state,
                            .state_words = words, .link = "night:2026-12-31", .day = needs_day(iso)};
}

static void needs_check_december_later(ctest_t *test) {
    CHECK_EQ_U64(test, needs_view.later_count, 4);
    CHECK_EQ_U64(test, needs_view.later[0].miss_count, 1);
    CHECK_EQ_STR(test, needs_view.later[0].miss, "\xc2\xb7 Line-up missing");
    CHECK_EQ_U64(test, needs_view.later[1].miss_count, 0);
    CHECK_EQ_U64(test, needs_view.later[2].miss_count, 1);
    CHECK_EQ_STR(test, needs_view.later[2].miss, "\xc2\xb7 Line-up missing");
    CHECK_EQ_U64(test, needs_view.later[3].miss_count, 0);
}

static void t_marks_december_and_after_card_with_count(ctest_t *test) {
    int64_t now = needs_utc("2026-12-28", 18, 0);
    needs_row_spec coming_rows[6] = {
        needs_make("e30", "2026-12-30", "open", ""),
        needs_make("e31", "2026-12-31", "open", ""),
        needs_make("e02", "2027-01-02", "open", ""),
        needs_make("e03", "2027-01-03", "draft", "Draft, not public"),
        needs_make("e04a", "2027-01-04", "open", ""),
        needs_make("e04b", "2027-01-04", "open", ""),
    };
    needs_due_row due_rows[3] = {
        {"e31", needs_day("2026-12-31"), {0}},
        {"e02", needs_day("2027-01-02"), {0}},
        {"e04a", needs_day("2027-01-04"), {0}},
    };
    needs_src_spec coming = {.rows = coming_rows, .count = 6};
    needs_due_spec due = {.rows = due_rows, .count = 3};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_U64(test, needs_view.need_count, 1);
    CHECK_EQ_STR(test, needs_view.need_text, "3 need you");
    CHECK_EQ_STR(test, needs_view.entries[0].state, "");
    CHECK_EQ_STR(test, needs_view.entries[0].tone, "");
    CHECK_EQ_STR(test, needs_view.entries[1].state, "Line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[1].tone, "warning");
    CHECK_EQ_STR(test, needs_view.entries[2].state, "Line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[3].state, "Draft, not public");
    CHECK_EQ_STR(test, needs_view.entries[4].state, "Line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[5].state, "");
    needs_check_december_later(test);
}

static void t_sold_out_keeps_its_words_and_singular_count(ctest_t *test) {
    int64_t now = needs_utc("2026-12-28", 18, 0);
    needs_row_spec coming_rows[2] = {
        needs_make("s1", "2026-12-30", "sold_out", "Sold out"),
        needs_make("s2", "2026-12-30", "open", ""),
    };
    needs_due_row due_rows[2] = {{"s1", needs_day("2026-12-30"), {0}}, {"s2", needs_day("2026-12-30"), {0}}};
    needs_src_spec coming = {.rows = coming_rows, .count = 2};
    needs_due_spec due = {.rows = due_rows, .count = 2};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_U64(test, needs_view.need_count, 1);
    CHECK_EQ_STR(test, needs_view.need_text, "1 needs you");
    CHECK_EQ_STR(test, needs_view.entries[0].state, "Sold out, line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[0].tone, "warning");
    CHECK_EQ_STR(test, needs_view.entries[1].state, "Line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[1].tone, "warning");
}

static void t_unasked_failed_or_empty_due_marks_nothing(ctest_t *test) {
    int64_t now = needs_utc("2026-12-28", 18, 0);
    needs_row_spec coming_rows[1] = {needs_make("s1", "2026-12-30", "sold_out", "Sold out")};
    needs_due_row due_rows[1] = {{"s1", needs_day("2026-12-30"), {0}}};
    needs_src_spec coming = {.rows = coming_rows, .count = 1};
    needs_due_spec due = {.rows = due_rows, .count = 1};
    needs_due_spec empty_due = {0};
    CHECK(test, needs_run(&coming, &due, MONTH_NOT_ASKED, now));
    CHECK_EQ_U64(test, needs_view.need_count, 0);
    CHECK_EQ_STR(test, needs_view.entries[0].state, "Sold out");
    CHECK_EQ_STR(test, needs_view.entries[0].tone, "");
    CHECK(test, needs_run(&coming, &due, MONTH_FAILED, now));
    CHECK_EQ_U64(test, needs_view.need_count, 0);
    CHECK_EQ_STR(test, needs_view.entries[0].state, "Sold out");
    CHECK(test, needs_run(&coming, &empty_due, MONTH_READ, now));
    CHECK_EQ_U64(test, needs_view.need_count, 0);
}

static void t_hostile_same_id_and_forty_marked_nights(ctest_t *test) {
    static needs_row_spec coming_rows[40];
    static needs_due_row due_rows[40];
    static char ids[40][12];
    static char dates[40][12];
    int64_t now = needs_utc("2026-12-28", 18, 0);
    int32_t start = needs_day("2026-12-28");
    for (uint32_t index = 0; index < 40u; index++) {
        core_buf_t id_buf;
        (void)core_buf_init(&id_buf, ids[index], sizeof ids[index]);
        core_buf_put_str(&id_buf, core_str_from_cstr("ev"));
        core_buf_put_u64(&id_buf, index + 1u);
        dates[index][words_date_text(start + (int32_t)index, dates[index], 10)] = '\0';
        coming_rows[index] = needs_make(core_buf_cstr(&id_buf), dates[index], "open", "");
        due_rows[index] = (needs_due_row){.event_id = "ev1", .day = start};
    }
    needs_src_spec coming = {.rows = coming_rows, .count = 40};
    needs_due_spec due = {.rows = due_rows, .count = 40};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_U64(test, needs_view.need_count, 1);
    CHECK_EQ_STR(test, needs_view.need_text, "1 needs you");
    CHECK_EQ_STR(test, needs_view.entries[0].state, "Line-up missing");
    CHECK_EQ_STR(test, needs_view.entries[1].state, "");
    for (uint32_t index = 0; index < 40u; index++) {
        due_rows[index] = (needs_due_row){.event_id = ids[index], .day = start + (int32_t)index};
    }
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_STR(test, needs_view.need_text, "40 need you");
    CHECK_EQ_STR(test, needs_view.entries[39].state, "Line-up missing");
}

CTEST_SUITE("month_needs",
            {"marks_december_and_after_card_with_count", t_marks_december_and_after_card_with_count},
            {"sold_out_keeps_its_words_and_singular_count", t_sold_out_keeps_its_words_and_singular_count},
            {"unasked_failed_or_empty_due_marks_nothing", t_unasked_failed_or_empty_due_marks_nothing},
            {"hostile_same_id_and_forty_marked_nights", t_hostile_same_id_and_forty_marked_nights})
