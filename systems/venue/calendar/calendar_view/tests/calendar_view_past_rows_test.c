#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { PAST_PLACE_BYTES = 32768, PAST_PAGE = 3, PAST_NIGHTS = 8, ID_BYTES = 36 };

static unsigned char past_place[PAST_PLACE_BYTES];
static uint32_t past_bytes;
static _Alignas(16) calendar_view_scratch past_scratch;

static int32_t past_pair(const char *digits) {
    return (digits[0] - '0') * 10 + digits[1] - '0';
}

static int64_t past_local(const char *text) {
    int32_t day = 0;
    int32_t second = past_pair(text + 11) * 3600 + past_pair(text + 14) * 60 + past_pair(text + 17);
    if (!eutime_day_from_text((core_str_t){text, 10}, &day)) return 0;
    return eutime_local_to_utc(day, second, VENUE_CALENDAR_UTC_OFFSET_S);
}

static bool past_event(unsigned number, const char *start, const char *end, const char *title) {
    return vb_published(number, past_local(start), past_local(end), title);
}

static calendar_view_upcoming_read past_read(const char *now, uint32_t before) {
    return (calendar_view_upcoming_read){.calendar = vb_staged(), .scratch = &past_scratch, .now_utc = past_local(now),
                                         .rows = PAST_PAGE, .days = CALENDAR_VIEW_PAST_DAYS, .before = before};
}

static bool past_collect(const char *now, uint32_t before) {
    calendar_view_upcoming_read read = past_read(now, before);
    return calendar_view_upcoming_collect(&read, past_place, sizeof past_place, &past_bytes);
}

static size_t past_count(void) {
    rows_data data;
    rows_place place = {0};
    size_t count = 0;
    if (!rows_data_open(&data, past_place, past_bytes, &calendar_view_upcoming_table)) return 0;
    while (rows_data_next(&data, &place)) count++;
    return count;
}

static const char *past_column(size_t row, const char *column) {
    static char word[96];
    char digits[ROWS_DIGITS_BYTES];
    rows_data data;
    rows_place place = {0};
    if (!rows_data_open(&data, past_place, past_bytes, &calendar_view_upcoming_table)) return "not open";
    for (size_t index = 0; index <= row; index++) {
        if (!rows_data_next(&data, &place)) return "no row";
    }
    core_str_t text = rows_data_text(&data, place, core_str_from_cstr(column), digits);
    size_t length = text.len < sizeof word - 1u ? text.len : sizeof word - 1u;
    memcpy(word, text.ptr, length);
    word[length] = '\0';
    return word;
}

static uint64_t past_left_out(void) {
    rows_data data;
    if (!rows_data_open(&data, past_place, past_bytes, &calendar_view_upcoming_table)) return 0;
    return rows_data_rest(&data, (rows_place){0, past_bytes}, CALENDAR_VIEW_SHAPE_UPCOMING);
}

static void t_what_is_over_is_listed_and_nothing_else(ctest_t *test) {
    CHECK(test, vb_standard());
    CHECK(test, past_event(1, "2026-12-01 22:00:00", "2026-12-02 04:00:00", "Long over"));
    CHECK(test, past_event(2, "2026-12-19 22:00:00", "2026-12-20 04:00:00", "Just over"));
    CHECK(test, past_event(3, "2026-12-19 23:00:00", "2026-12-20 04:00:01", "Still running"));
    CHECK(test, past_event(4, "2026-12-26 22:00:00", "2026-12-27 04:00:00", "To come"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, past_collect("2026-12-20 04:00:00", 0));
    CHECK_EQ_U64(test, past_count(), 2);
    CHECK_EQ_STR(test, past_column(0, "title"), "Just over");
    CHECK_EQ_STR(test, past_column(1, "title"), "Long over");
    CHECK_EQ_STR(test, past_column(0, "to"), "night:2026-12-19");
}

static void t_the_day_has_its_month_and_an_old_one_its_year(ctest_t *test) {
    CHECK(test, vb_standard());
    CHECK(test, past_event(1, "2025-12-27 22:00:00", "2025-12-28 04:00:00", "Last year"));
    CHECK(test, past_event(2, "2026-12-19 22:00:00", "2026-12-20 04:00:00", "This year"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, past_collect("2026-12-20 10:00:00", 0));
    CHECK_EQ_STR(test, past_column(0, "day_words"), "Sat 19 Dec, 22:00");
    CHECK_EQ_STR(test, past_column(1, "day_words"), "Sat 27 Dec 2025, 22:00");
    CHECK_EQ_STR(test, past_column(0, "day_short"), "Sat 19 Dec");
    CHECK_EQ_STR(test, past_column(1, "day_short"), "Sat 27 Dec 2025");
    CHECK_EQ_STR(test, past_column(1, "end_words"), "22:00");
}

static void t_no_week_heads_stand_among_the_past(ctest_t *test) {
    CHECK(test, vb_standard());
    CHECK(test, past_event(1, "2026-12-19 22:00:00", "2026-12-20 04:00:00", "The one"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, past_collect("2026-12-20 10:00:00", 0));
    static const char head[] = "This week";
    bool found = false;
    for (size_t place = 0; place + sizeof head - 1u <= past_bytes; place++) found = found || memcmp(past_place + place, head, sizeof head - 1u) == 0;
    CHECK(test, !found);
}

typedef struct past_night {
    const char *start;
    const char *end;
    const char *title;
    uint8_t status;
} past_night;

static bool past_in_state(unsigned number, past_night night) {
    venue_calendar_entry *entry = vb_event(number, past_local(night.start), past_local(night.end), night.title);
    if (entry == NULL) return false;
    entry->core.status = night.status;
    return true;
}

static bool past_book_of(uint8_t fourth_and_seventh) {
    static const char *const starts[PAST_NIGHTS] = {"2026-12-11 22:00:00", "2026-12-12 22:00:00", "2026-12-13 22:00:00",
                                                    "2026-12-14 22:00:00", "2026-12-15 22:00:00", "2026-12-16 22:00:00",
                                                    "2026-12-17 22:00:00", "2026-12-18 22:00:00"};
    static const char *const ends[PAST_NIGHTS] = {"2026-12-11 23:00:00", "2026-12-12 23:00:00", "2026-12-13 23:00:00",
                                                  "2026-12-14 23:00:00", "2026-12-15 23:00:00", "2026-12-16 23:00:00",
                                                  "2026-12-17 23:00:00", "2026-12-18 23:00:00"};
    static const char *const titles[PAST_NIGHTS] = {"N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8"};
    if (!vb_standard()) return false;
    for (unsigned index = 0; index < PAST_NIGHTS; index++) {
        uint8_t status = index == 3u || index == 6u ? fourth_and_seventh : VENUE_CALENDAR_STATUS_PUBLISHED;
        if (!past_in_state(index + 1u, (past_night){starts[index], ends[index], titles[index], status})) return false;
    }
    return true;
}

static bool past_book(void) {
    return past_book_of(VENUE_CALENDAR_STATUS_PUBLISHED) && calendar_view_vb_publish() == EVTEST_OK;
}

static bool past_mixed_book(void) {
    static const uint8_t gone[] = {0, 3, 4};
    if (!past_book_of(VENUE_CALENDAR_STATUS_COMPLETED)) return false;
    for (unsigned index = 0; index < sizeof gone; index++) {
        if (!past_in_state(9u + index, (past_night){"2026-12-15 12:00:00", "2026-12-15 13:00:00", "Not listed", gone[index]})) return false;
    }
    if (!past_in_state(12u, (past_night){"2026-12-19 22:00:00", "2026-12-20 10:00:01", "Marked too soon", VENUE_CALENDAR_STATUS_COMPLETED})) return false;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool past_next(uint32_t *before) {
    char room[ID_BYTES + 1];
    calendar_view_upcoming_read read = past_read("2026-12-20 10:00:00", 0);
    memcpy(room, past_column(past_count() - 1u, "id"), ID_BYTES);
    return calendar_view_upcoming_before(&read, (core_str_t){room, ID_BYTES}, before);
}

static bool past_turns_to(uint32_t expected, const char *first) {
    uint32_t before = 0;
    if (!past_next(&before) || before != expected || !past_collect("2026-12-20 10:00:00", before)) return false;
    return strcmp(past_column(0, "title"), first) == 0;
}

static void t_a_completed_night_shows_its_time_like_the_others(ctest_t *test) {
    CHECK(test, past_mixed_book() && past_collect("2026-12-20 10:00:00", 0));
    CHECK_EQ_STR(test, past_column(1, "title"), "N7");
    CHECK_EQ_STR(test, past_column(1, "state"), "completed");
    CHECK_EQ_STR(test, past_column(1, "end_words"), "22:00");
    CHECK_EQ_STR(test, past_column(1, "day_short"), "Thu 17 Dec");
    CHECK_EQ_STR(test, past_column(1, "to"), "night:2026-12-17");
}

static void t_pages_over_mixed_states_lose_and_repeat_nothing(ctest_t *test) {
    CHECK(test, past_mixed_book() && past_collect("2026-12-20 10:00:00", 0));
    CHECK_EQ_STR(test, past_column(0, "title"), "N8");
    CHECK_EQ_U64(test, past_left_out(), 5);
    CHECK(test, past_turns_to(3, "N5") && past_turns_to(6, "N2"));
    CHECK_EQ_U64(test, past_count(), 2);
    CHECK_EQ_STR(test, past_column(1, "title"), "N1");
}

static void t_three_pages_and_the_last_one(ctest_t *test) {
    uint32_t before = 0;
    CHECK(test, past_book() && past_collect("2026-12-20 10:00:00", 0));
    CHECK_EQ_STR(test, past_column(0, "title"), "N8");
    CHECK_EQ_U64(test, past_left_out(), 5);
    CHECK(test, past_turns_to(3, "N5"));
    CHECK(test, past_turns_to(6, "N2"));
    CHECK_EQ_U64(test, past_count(), 2);
    CHECK_EQ_U64(test, past_left_out(), 0);
    CHECK(test, !past_next(&before) && before == 0u);
}

CTEST_SUITE("calendar_view_past_rows",
            {"what_is_over_is_listed_and_nothing_else", t_what_is_over_is_listed_and_nothing_else},
            {"the_day_has_its_month_and_an_old_one_its_year", t_the_day_has_its_month_and_an_old_one_its_year},
            {"no_week_heads_stand_among_the_past", t_no_week_heads_stand_among_the_past},
            {"three_pages_and_the_last_one", t_three_pages_and_the_last_one},
            {"a_completed_night_shows_its_time_like_the_others", t_a_completed_night_shows_its_time_like_the_others},
            {"pages_over_mixed_states_lose_and_repeat_nothing", t_pages_over_mixed_states_lose_and_repeat_nothing})
