#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum {
    DUE_ROW_CAP = 64,
    DUE_ID_BYTES = 48,
    DUE_STATUS_DRAFT = 0,
    DUE_STATUS_PUBLISHED = 1,
    DUE_STATUS_COMPLETED = 2,
    DUE_STATUS_CANCELLED = 3,
    DUE_STATUS_HIDDEN = 4
};

typedef struct due_view {
    char row_ids[DUE_ROW_CAP][DUE_ID_BYTES];
    char days[DUE_ROW_CAP][24];
    uint64_t rest;
    uint32_t count;
    uint8_t reserved[4];
} due_view;

static calendar_view_scratch due_scratch;
static calendar_view_kit_reply due_reply;
static due_view due_found;

static void due_copy(char *dest, size_t capacity, core_str_t value) {
    size_t length = value.len < capacity - 1u ? value.len : capacity - 1u;
    if (length > 0u) memcpy(dest, value.ptr, length);
    dest[length] = '\0';
}

static bool due_collect(int64_t now_utc) {
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    calendar_view_line_up_due_read read = {
        .calendar = vb_staged(),
        .content = vb_staged_content(),
        .scratch = &due_scratch,
        .now_utc = now_utc,
    };
    memset(&due_found, 0, sizeof due_found);
    if (!calendar_view_line_up_due_collect(&read, due_reply.place, sizeof due_reply.place, &due_reply.bytes)) return false;
    if (!rows_data_open(&data, due_reply.place, due_reply.bytes, &calendar_view_line_up_due_table)) return false;
    due_found.rest = rows_data_rest(&data, (rows_place){.end = data.bytes}, calendar_view_line_up_due_table.shape);
    while (rows_data_next(&data, &place) && due_found.count < DUE_ROW_CAP) {
        due_copy(due_found.row_ids[due_found.count], sizeof due_found.row_ids[0],
                 rows_data_text(&data, place, core_str_from_cstr("id"), digits));
        due_copy(due_found.days[due_found.count], sizeof due_found.days[0],
                 rows_data_text(&data, place, core_str_from_cstr("night_day"), digits));
        due_found.count++;
    }
    return true;
}

static void due_add_event(unsigned number, const char *start_text, const char *end_text, uint8_t status) {
    venue_calendar_entry *entry = vb_event(number, calendar_view_kit_local(start_text),
                                           calendar_view_kit_local(end_text), "Night");
    entry->core.status = status;
}

static void due_add_djs(unsigned number, const char *djs) {
    venue_calendar_content *content = vb_staged_content();
    venue_calendar_content_entry *entry = &content->entries[content->n_entries];
    size_t length = strlen(djs);
    memset(entry, 0, sizeof *entry);
    vb_event_id(entry->event_id, number);
    entry->used = 1u;
    entry->has_content = 1u;
    if (length > sizeof entry->djs) length = sizeof entry->djs;
    memcpy(entry->djs, djs, length);
    entry->djs_bytes = (uint16_t)length;
    content->n_entries++;
}

static void t_table_is_sound_and_all_facts(ctest_t *test) {
    CHECK(test, rows_table_sound(&calendar_view_line_up_due_table));
    CHECK(test, rows_table_facts(&calendar_view_line_up_due_table));
}

static void t_seven_day_window_and_states(ctest_t *test) {
    int64_t now_utc = calendar_view_kit_local("2026-12-28 18:00:00");
    char expected_two[WORDS_UUID_BYTES + 1];
    char expected_three[WORDS_UUID_BYTES + 1];
    char expected_five[WORDS_UUID_BYTES + 1];
    uint8_t identity[16];
    CHECK(test, vb_reset());
    due_add_event(1u, "2026-12-30 22:00:00", "2026-12-31 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_djs(1u, "DJ Ada\n");
    due_add_event(2u, "2026-12-31 22:00:00", "2027-01-01 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(3u, "2027-01-02 22:00:00", "2027-01-03 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(4u, "2027-01-03 22:00:00", "2027-01-04 04:00:00", DUE_STATUS_DRAFT);
    due_add_event(5u, "2027-01-04 17:59:00", "2027-01-04 23:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(6u, "2027-01-04 18:01:00", "2027-01-05 00:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(7u, "2026-12-29 22:00:00", "2026-12-30 04:00:00", DUE_STATUS_HIDDEN);
    due_add_event(8u, "2026-12-29 23:00:00", "2026-12-30 04:00:00", DUE_STATUS_CANCELLED);
    due_add_event(9u, "2026-12-29 23:30:00", "2026-12-30 04:00:00", DUE_STATUS_COMPLETED);
    CHECK(test, due_collect(now_utc));
    CHECK_EQ_U64(test, due_found.count, 3);
    CHECK_EQ_U64(test, due_found.rest, 0);
    vb_event_id(identity, 2u);
    expected_two[words_uuid_text(identity, expected_two, WORDS_UUID_BYTES)] = '\0';
    vb_event_id(identity, 3u);
    expected_three[words_uuid_text(identity, expected_three, WORDS_UUID_BYTES)] = '\0';
    vb_event_id(identity, 5u);
    expected_five[words_uuid_text(identity, expected_five, WORDS_UUID_BYTES)] = '\0';
    CHECK_EQ_STR(test, due_found.row_ids[0], expected_two);
    CHECK_EQ_STR(test, due_found.row_ids[1], expected_three);
    CHECK_EQ_STR(test, due_found.row_ids[2], expected_five);
}

static void t_running_and_ended_events(ctest_t *test) {
    int64_t now_utc = calendar_view_kit_local("2026-12-28 23:00:00");
    char expected_running[WORDS_UUID_BYTES + 1];
    uint8_t identity[16];
    CHECK(test, vb_reset());
    due_add_event(1u, "2026-12-28 22:00:00", "2026-12-29 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(2u, "2026-12-27 22:00:00", "2026-12-28 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_event(3u, "2026-12-28 18:00:00", "2026-12-28 23:00:00", DUE_STATUS_PUBLISHED);
    CHECK(test, due_collect(now_utc));
    CHECK_EQ_U64(test, due_found.count, 1);
    vb_event_id(identity, 1u);
    expected_running[words_uuid_text(identity, expected_running, WORDS_UUID_BYTES)] = '\0';
    CHECK_EQ_STR(test, due_found.row_ids[0], expected_running);
}

static void t_empty_djs_and_sold_out_count_as_due(ctest_t *test) {
    int64_t now_utc = calendar_view_kit_local("2026-12-28 18:00:00");
    venue_calendar_entry *sold = NULL;
    CHECK(test, vb_reset());
    due_add_event(1u, "2026-12-29 22:00:00", "2026-12-30 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_djs(1u, "");
    due_add_event(2u, "2026-12-30 22:00:00", "2026-12-31 04:00:00", DUE_STATUS_PUBLISHED);
    due_add_djs(2u, "\n\n");
    sold = vb_event(3u, calendar_view_kit_local("2026-12-31 22:00:00"),
                    calendar_view_kit_local("2027-01-01 04:00:00"), "Sold");
    sold->core.status = DUE_STATUS_PUBLISHED;
    sold->core.flags = 1u;
    CHECK(test, due_collect(now_utc));
    CHECK_EQ_U64(test, due_found.count, 3);
}

static void t_cap_at_forty_and_null_inputs(ctest_t *test) {
    int64_t now_utc = calendar_view_kit_local("2026-12-28 18:00:00");
    uint32_t bytes = 1u;
    calendar_view_line_up_due_read bad = {0};
    CHECK(test, vb_reset());
    for (unsigned number = 1u; number <= 45u; number++) {
        int64_t start_utc = now_utc + (int64_t)number * 3600;
        venue_calendar_entry *entry = vb_event(number, start_utc, start_utc + 3600, "Set");
        entry->core.status = DUE_STATUS_PUBLISHED;
    }
    CHECK(test, due_collect(now_utc));
    CHECK_EQ_U64(test, due_found.count, 40);
    CHECK_EQ_U64(test, due_found.rest, 5);
    CHECK(test, !calendar_view_line_up_due_collect(NULL, due_reply.place, sizeof due_reply.place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    bad.calendar = vb_staged();
    bad.scratch = &due_scratch;
    CHECK(test, !calendar_view_line_up_due_collect(&bad, due_reply.place, sizeof due_reply.place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_near_int64_max_does_not_overflow(ctest_t *test) {
    CHECK(test, vb_reset());
    vb_event(1u, INT64_MAX - 10, INT64_MAX, "Far")->core.status = DUE_STATUS_PUBLISHED;
    CHECK(test, due_collect(INT64_MAX - 100));
    CHECK_EQ_U64(test, due_found.count, 1);
}

CTEST_SUITE("calendar_view_line_up_due",
            {"table_is_sound_and_all_facts", t_table_is_sound_and_all_facts},
            {"seven_day_window_and_states", t_seven_day_window_and_states},
            {"running_and_ended_events", t_running_and_ended_events},
            {"empty_djs_and_sold_out_count_as_due", t_empty_djs_and_sold_out_count_as_due},
            {"cap_at_forty_and_null_inputs", t_cap_at_forty_and_null_inputs},
            {"near_int64_max_does_not_overflow", t_near_int64_max_does_not_overflow})
