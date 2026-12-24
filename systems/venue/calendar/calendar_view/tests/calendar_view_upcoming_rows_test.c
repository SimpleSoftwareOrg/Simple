#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { FULL_TEXT_BYTES = 11406, BOOKED = 512, FIRST_START = 1796500800, APART = 3600, ASKED = 50 };

static const uint64_t full_text_hash = 630708814012868935u;

static const char golden_columns[] =
    "[{\"event\":\"e1000000-0000-0000-0000-000000000001\",\"title\":\"Spring social\",\"day_words\":\"Tomorrow, 2"
    "2:00\"},"
    "{\"event\":\"e1000000-0000-0000-0000-000000000002\",\"title\":\"Odd \\\"night\\\"\",\"day_words\":\"Sun 6 De"
    "c, 23:00\"}]";

static const char golden_upcoming[] =
    "{\"now_utc\":\"2026-12-04T10:00:00Z\",\"count\":2,\"events\":[{\"name\":\"Spring social\",\"start_utc\":\"2026"
    "-12-05T20:00:00Z\",\"end_utc\":\"2026-12-06T02:00:00Z\",\"brand\":\"Party Hall\",\"kind\":\"social\",\"sold_ou"
    "t\":true,\"url\":\"https://events.example/e/spring\"},{\"name\":\"Odd \\\"night\\\"\",\"start_utc\":\"2026-12-"
    "06T21:00:00Z\",\"end_utc\":\"2026-12-07T03:00:00Z\",\"brand\":\"Garden Stage\",\"kind\":\"party\",\"sold_out"
    "\":false}]}";

static bool nights(void) {
    venue_calendar_entry *first;
    venue_calendar_entry *second;
    if (!vb_standard()) return false;
    first = vb_event(1, 1796500800, 1796522400, "Spring social");
    second = vb_event(2, 1796590800, 1796612400, "Odd \"night\"");
    if (first == NULL || second == NULL) return false;
    first->core.kind = 2;
    first->core.flags = 1;
    memcpy(first->slug, "spring", 6);
    second->core.brand = 2;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_text_of_upcoming_is_unchanged(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, nights());
    vb_set_now(VB_NOON_DEC_4);
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK_EQ_STR(test, calendar_view_vb_text(), golden_upcoming);
}

static uint64_t hash_of(const char *text) {
    uint64_t hash = 1469598103934665603u;
    for (size_t place = 0; text[place] != 0; place++) hash = (hash ^ (unsigned char)text[place]) * 1099511628211u;
    return hash;
}

static bool full_book(void) {
    if (!vb_standard()) return false;
    for (unsigned number = 1; number <= BOOKED; number++) {
        int64_t start = FIRST_START + (int64_t)(BOOKED - number) * APART;
        venue_calendar_entry *entry = vb_event(number, start, start + APART, "A night with a rather long name that fills it");
        if (entry == NULL) return false;
        memcpy(entry->slug, "long-night-slug", 15);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_text_of_a_full_book_is_unchanged(ctest_t *test) {
    calendar_answered answered = vb_upcoming(ASKED, 0);
    CHECK(test, full_book());
    vb_set_now(VB_NOON_DEC_4);
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK_EQ_U64(test, strlen(calendar_view_vb_text()), FULL_TEXT_BYTES);
    CHECK_EQ_U64(test, hash_of(calendar_view_vb_text()), full_text_hash);
}

enum { PLACE_BYTES = 65488, JSON_BYTES = 65536, CLEAN_BYTES = 512, ROUNDS = 50, NANOS = 1000000000 };

static unsigned char upcoming_place[PLACE_BYTES];
static uint32_t upcoming_bytes;
static char upcoming_json[JSON_BYTES];
static char upcoming_clean[CLEAN_BYTES];
static _Alignas(16) calendar_view_scratch upcoming_scratch;

static core_str_t upcoming_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool upcoming_collect_at(uint8_t limit, int64_t now_utc) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &upcoming_scratch, .now_utc = now_utc,
                                        .rows = limit};
    return calendar_view_upcoming_collect(&read, upcoming_place, sizeof upcoming_place, &upcoming_bytes);
}

static bool upcoming_collect(uint8_t limit) {
    return upcoming_collect_at(limit, VB_NOON_DEC_4);
}

static bool upcoming_rows_json(const rows_data *data, json_writer_t *writer) {
    rows_words words = {.place = upcoming_clean, .capacity = sizeof upcoming_clean, .shown = upcoming_shown,
                        .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static const char *upcoming_written(void) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place unnamed;
    if (!rows_data_open(&data, upcoming_place, upcoming_bytes, &calendar_view_upcoming_table)) return "not open";
    if (rows_data_unnamed(&data, &unnamed)) return "unnamed";
    if (!core_buf_init(&out, upcoming_json, sizeof upcoming_json) || !json_w_init(&writer, &out)) return "no writer";
    if (!upcoming_rows_json(&data, &writer)) return "not written";
    upcoming_json[core_buf_str(&out).len] = 0;
    return upcoming_json;
}

static uint64_t upcoming_left_out(void) {
    rows_data data;
    if (!rows_data_open(&data, upcoming_place, upcoming_bytes, &calendar_view_upcoming_table)) return 0;
    return rows_data_rest(&data, (rows_place){0, upcoming_bytes}, CALENDAR_VIEW_SHAPE_UPCOMING);
}

static void t_upcoming_gives_named_columns(ctest_t *test) {
    CHECK(test, nights() && upcoming_collect(ASKED));
    CHECK_EQ_STR(test, upcoming_written(), golden_columns);
}

static bool upcoming_says(int64_t now_utc, const char *words) {
    return upcoming_collect_at(ASKED, now_utc) && strstr(upcoming_written(), words) != NULL;
}

static void t_an_evening_of_the_day_is_tonight(ctest_t *test) {
    CHECK(test, nights());
    CHECK(test, upcoming_says(FIRST_START, "\"day_words\":\"Tonight, 22:00\""));
    CHECK(test, upcoming_says(FIRST_START - 15 * APART, "\"day_words\":\"Tonight, 22:00\""));
    CHECK(test, upcoming_says(FIRST_START - 15 * APART - 1, "\"day_words\":\"Tomorrow, 22:00\""));
    CHECK(test, vb_event(1, FIRST_START - 5 * APART, FIRST_START, "Afternoon") != NULL && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, upcoming_says(FIRST_START - 15 * APART, "\"day_words\":\"Today, 17:00\""));
}

static bool upcoming_days(uint8_t days, uint8_t limit) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &upcoming_scratch, .now_utc = FIRST_START, .rows = limit, .days = days};
    return calendar_view_upcoming_collect(&read, upcoming_place, sizeof upcoming_place, &upcoming_bytes);
}

static void upcoming_only(ctest_t *test, uint8_t days, const char *title, const char *other) {
    CHECK(test, upcoming_days(days, 1));
    CHECK_EQ_U64(test, upcoming_left_out(), 0);
    CHECK(test, strstr(upcoming_written(), title) != NULL && strstr(upcoming_written(), other) == NULL);
}

static void t_this_day_and_the_later_ones_come_apart(ctest_t *test) {
    CHECK(test, nights());
    upcoming_only(test, CALENDAR_VIEW_THIS_DAY, "Spring social", "Odd");
    upcoming_only(test, CALENDAR_VIEW_LATER_DAYS, "Odd", "Spring social");
    CHECK(test, upcoming_days(CALENDAR_VIEW_EVERY_DAY, 1) && upcoming_left_out() == 1);
    CHECK(test, !upcoming_days(3, 1));
}

static void t_the_days_of_a_full_book_add_up(ctest_t *test) {
    uint64_t today;
    CHECK(test, full_book());
    CHECK(test, upcoming_days(CALENDAR_VIEW_THIS_DAY, 1));
    today = upcoming_left_out() + 1;
    CHECK(test, today > 1 && upcoming_days(CALENDAR_VIEW_LATER_DAYS, 1));
    CHECK_EQ_U64(test, today + upcoming_left_out() + 1, BOOKED);
}

static int64_t upcoming_nanos(void) {
    struct timespec now;
    (void)timespec_get(&now, TIME_UTC);
    return (int64_t)now.tv_sec * NANOS + now.tv_nsec;
}

static void t_a_full_book_is_collected_and_measured(ctest_t *test) {
    CHECK(test, full_book());
    int64_t before = upcoming_nanos();
    bool collected = true;
    for (int round = 0; round < ROUNDS; round++) collected = collected && upcoming_collect(ASKED);
    fprintf(stderr, "MEASURE calendar.upcoming: %lld us each, %u bytes\n",
            (long long)((upcoming_nanos() - before) / ROUNDS / 1000), upcoming_bytes);
    CHECK(test, collected);
    CHECK(test, upcoming_written()[0] == '[');
    CHECK_EQ_U64(test, upcoming_left_out(), BOOKED - ASKED);
}

CTEST_SUITE("calendar_view_upcoming_rows", {"the_text_of_upcoming_is_unchanged", t_the_text_of_upcoming_is_unchanged},
            {"the_text_of_a_full_book_is_unchanged", t_the_text_of_a_full_book_is_unchanged},
            {"upcoming_gives_named_columns", t_upcoming_gives_named_columns},
            {"an_evening_of_the_day_is_tonight", t_an_evening_of_the_day_is_tonight},
            {"this_day_and_the_later_ones_come_apart", t_this_day_and_the_later_ones_come_apart},
            {"the_days_of_a_full_book_add_up", t_the_days_of_a_full_book_add_up},
            {"a_full_book_is_collected_and_measured", t_a_full_book_is_collected_and_measured})
