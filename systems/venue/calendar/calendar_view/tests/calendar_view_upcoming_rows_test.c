#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { FULL_TEXT_BYTES = 11406, BOOKED = 512, FIRST_START = 1796500800, APART = 3600, ASKED = 50 };

static const uint64_t full_text_hash = 630708814012868935u;

static const char golden_columns[] =
    "[{\"id\":\"e1000000-0000-0000-0000-000000000001\",\"title\":\"Spring social\",\"title_short\":\"Spring social\","
    "\"night_day\":20792,\"start_at\":1796500800,\"end_at\":1796522400,\"near\":\"tomorrow\",\"running\":false,\"from_before\":false,"
    "\"week\":\"this\",\"week_first\":true,\"kind\":\"social\",\"state\":\"sold_out\",\"to_night\":\"night:2026-12-05\","
    "\"event\":\"e1000000-0000-0000-0000-000000000001\",\"day_words\":\"Tomorrow, 22:00\",\"start\":\"22:00\",\"end_words\":\"Sold out\",\"day_short\":\"Sat 5\","
    "\"night\":20792,\"end\":240,\"state_words\":\"Sold out\",\"to\":\"night:2026-12-05\",\"series\":null,"
    "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]},"
    "{\"id\":\"e1000000-0000-0000-0000-000000000002\",\"title\":\"Odd \\\"night\\\"\",\"title_short\":\"Odd \\\"night\\\"\","
    "\"night_day\":20793,\"start_at\":1796590800,\"end_at\":1796612400,\"near\":\"other\",\"running\":false,\"from_before\":false,"
    "\"week\":\"this\",\"week_first\":false,\"kind\":\"party\",\"state\":\"open\",\"to_night\":\"night:2026-12-06\","
    "\"event\":\"e1000000-0000-0000-0000-000000000002\",\"day_words\":\"Sun 6 Dec, 23:00\",\"start\":\"23:00\",\"end_words\":\"23:00\",\"day_short\":\"Sun 6\","
    "\"night\":20793,\"end\":300,\"state_words\":\"\",\"to\":\"night:2026-12-06\",\"series\":null,\"begins_this\":[],\"begins_next\":[],\"begins_later\":[]}]";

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
    CHECK(test, upcoming_days(CALENDAR_VIEW_FROM_THIS_DAY, 1) && upcoming_left_out() == 1);
    CHECK(test, strstr(upcoming_written(), "Spring social") != NULL);
    CHECK(test, !upcoming_days(5, 1));
}

typedef struct upcoming_case {
    const char *start;
    const char *end;
    const char *now;
    const char *tonight;
    const char *later;
} upcoming_case;

static const char NOT_THERE[] = "[]";

static int32_t upcoming_pair(const char *digits) {
    return (digits[0] - '0') * 10 + digits[1] - '0';
}

static int64_t upcoming_local(const char *text) {
    int32_t day = 0;
    int32_t second = upcoming_pair(text + 11) * 3600 + upcoming_pair(text + 14) * 60 + upcoming_pair(text + 17);
    if (!eutime_day_from_text((core_str_t){text, 10}, &day)) return 0;
    return eutime_local_to_utc(day, second, VENUE_CALENDAR_UTC_OFFSET_S);
}

static bool upcoming_one(const char *start, const char *end) {
    if (!vb_standard() || vb_event(1, upcoming_local(start), upcoming_local(end), "The one") == NULL) return false;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static const char *upcoming_block(uint8_t days, const char *now) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &upcoming_scratch, .now_utc = upcoming_local(now), .rows = ASKED, .days = days};
    if (!calendar_view_upcoming_collect(&read, upcoming_place, sizeof upcoming_place, &upcoming_bytes)) return "not collected";
    return upcoming_written();
}

static void upcoming_check_block(ctest_t *test, const upcoming_case *seen, uint8_t days, const char *words) {
    const char *shown = upcoming_block(days, seen->now);
    if (words == NULL) {
        CHECK_EQ_STR(test, shown, NOT_THERE);
    } else {
        CHECK_EQ_STR(test, strstr(shown, words) != NULL ? words : shown, words);
    }
}

static void upcoming_check(ctest_t *test, const upcoming_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, upcoming_one(cases[index].start, cases[index].end));
        upcoming_check_block(test, &cases[index], CALENDAR_VIEW_THIS_DAY, cases[index].tonight);
        upcoming_check_block(test, &cases[index], CALENDAR_VIEW_LATER_DAYS, cases[index].later);
    }
}

static void t_the_start_is_the_hour_alone_in_venue_time(ctest_t *test) {
    static const char *const starts[][2] = {{"2026-12-26 00:00:00", "\"start\":\"00:00\""}, {"2026-12-26 09:05:59", "\"start\":\"09:05\""},
                                            {"2026-12-26 23:59:59", "\"start\":\"23:59\""}, {"2027-07-10 22:00:00", "\"start\":\"22:00\""}};
    for (size_t index = 0; index < sizeof starts / sizeof starts[0]; index++) {
        CHECK(test, upcoming_one(starts[index][0], "2027-07-11 04:00:00"));
        CHECK(test, strstr(upcoming_block(CALENDAR_VIEW_EVERY_DAY, "2026-12-24 12:00:00"), starts[index][1]) != NULL);
    }
}

static bool upcoming_says_start(const char *now, const char *start) {
    const char *shown = strstr(upcoming_block(CALENDAR_VIEW_THIS_DAY, now), "\"start\":");
    return shown != NULL && strncmp(shown + 8, start, strlen(start)) == 0;
}

static void t_a_night_of_an_earlier_day_says_since_when_it_runs(ctest_t *test) {
    CHECK(test, upcoming_one("2026-12-31 22:00:00", "2027-01-01 09:00:00"));
    CHECK(test, upcoming_says_start("2026-12-31 21:59:59", "\"22:00\"") && upcoming_says_start("2027-01-01 00:00:00", "\"22:00\""));
    CHECK(test, upcoming_says_start("2027-01-01 06:59:59", "\"22:00\""));
    CHECK(test, upcoming_says_start("2027-01-01 07:00:00", "\"since 22:00\""));
    CHECK(test, strstr(upcoming_block(CALENDAR_VIEW_FROM_THIS_DAY, "2027-01-01 08:59:59"), "The one") != NULL);
    CHECK_EQ_STR(test, upcoming_block(CALENDAR_VIEW_FROM_THIS_DAY, "2027-01-01 09:00:00"), NOT_THERE);
    CHECK(test, upcoming_says_start("2027-01-01 08:59:59", "\"since 22:00\""));
    CHECK_EQ_STR(test, upcoming_block(CALENDAR_VIEW_THIS_DAY, "2027-01-01 09:00:00"), NOT_THERE);
}

static void t_two_nights_at_the_same_hour_are_told_apart(ctest_t *test) {
    const char *shown;
    CHECK(test, vb_standard());
    CHECK(test, vb_published(1, upcoming_local("2026-12-31 22:00:00"), upcoming_local("2027-01-01 09:00:00"), "Old year"));
    CHECK(test, vb_published(2, upcoming_local("2027-01-01 22:00:00"), upcoming_local("2027-01-02 05:00:00"), "New year"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    shown = upcoming_block(CALENDAR_VIEW_THIS_DAY, "2027-01-01 08:00:00");
    CHECK(test, strstr(shown, "\"day_words\":\"Tonight, 22:00\",\"start\":\"since 22:00\"") != NULL);
    CHECK(test, strstr(shown, "\"day_words\":\"Tonight, 22:00\",\"start\":\"22:00\"") != NULL);
    shown = upcoming_block(CALENDAR_VIEW_THIS_DAY, "2027-01-01 09:00:00");
    CHECK(test, strstr(shown, "Old year") == NULL && strstr(shown, "\"start\":\"22:00\"") != NULL);
}

static void t_the_evening_is_over_when_a_night_of_it_has_ended(ctest_t *test) {
    static const char *const cases[][2] = {{"2026-12-31 07:00:00", ""}, {"2027-01-01 03:59:59", ""}, {"2027-01-01 04:00:00", "over"},
                                           {"2027-01-01 06:59:59", "over"}, {"2027-01-01 07:00:00", ""}};
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &upcoming_scratch};
    CHECK(test, upcoming_one("2026-12-31 22:00:00", "2027-01-01 04:00:00"));
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        read.now_utc = upcoming_local(cases[index][0]);
        CHECK_EQ_STR(test, calendar_view_evening_over(&read) ? "over" : "", cases[index][1]);
    }
    CHECK(test, upcoming_one("2026-12-30 22:00:00", "2026-12-31 09:00:00"));
    read.now_utc = upcoming_local("2026-12-31 10:00:00");
    CHECK(test, !calendar_view_evening_over(&read) && !calendar_view_evening_over(NULL));
}

static void t_a_night_belongs_to_tonight_until_it_ends(ctest_t *test) {
    static const upcoming_case cases[] = {
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-25 06:59:59", NULL, "\"Tomorrow, 22:00\""},
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-25 07:00:00", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-26 06:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-26 07:00:00", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-26 08:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 09:00:00", "2026-12-26 09:00:00", NULL, NULL},
        {"2026-12-25 22:00:00", "2026-12-26 04:00:00", "2026-12-26 03:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 04:00:00", "2026-12-26 04:00:00", NULL, NULL},
    };
    upcoming_check(test, cases, sizeof cases / sizeof cases[0]);
    CHECK(test, upcoming_one("2026-12-25 22:00:00", "2026-12-26 04:00:00"));
    CHECK(test, strstr(upcoming_block(CALENDAR_VIEW_EVERY_DAY, "2026-12-26 04:00:00"), "The one") != NULL);
}

static void t_a_start_belongs_to_its_own_day_from_seven_on(ctest_t *test) {
    static const upcoming_case cases[] = {
        {"2026-12-26 06:59:59", "2026-12-26 10:00:00", "2026-12-25 18:00:00", "\"Tonight, 06:59\"", NULL},
        {"2026-12-26 07:00:00", "2026-12-26 10:00:00", "2026-12-25 18:00:00", NULL, "\"Tomorrow, 07:00\""},
        {"2026-12-26 11:00:00", "2026-12-26 14:00:00", "2026-12-25 18:00:00", NULL, "\"Tomorrow, 11:00\""},
        {"2026-12-26 11:00:00", "2026-12-26 14:00:00", "2026-12-26 06:59:59", NULL, "\"Tomorrow, 11:00\""},
        {"2026-12-26 11:00:00", "2026-12-26 14:00:00", "2026-12-26 07:00:00", "\"Today, 11:00\"", NULL},
        {"2026-12-26 11:59:59", "2026-12-26 14:00:00", "2026-12-25 18:00:00", NULL, "\"Tomorrow, 11:59\""},
        {"2026-12-26 12:00:00", "2026-12-26 14:00:00", "2026-12-25 18:00:00", NULL, "\"Tomorrow, 12:00\""},
        {"2026-12-26 11:00:00", "2026-12-26 14:00:00", "2026-12-24 18:00:00", NULL, "\"Sat 26 Dec, 11:00\""},
        {"2026-12-26 17:59:59", "2026-12-26 23:00:00", "2026-12-26 12:00:00", "\"Today, 17:59\"", NULL},
        {"2026-12-26 18:00:00", "2026-12-26 23:00:00", "2026-12-26 12:00:00", "\"Tonight, 18:00\"", NULL},
    };
    upcoming_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_midnight_does_not_part_a_night(ctest_t *test) {
    static const upcoming_case cases[] = {
        {"2026-12-25 23:59:59", "2026-12-26 04:00:00", "2026-12-25 18:00:00", "\"Tonight, 23:59\"", NULL},
        {"2026-12-26 00:00:00", "2026-12-26 04:00:00", "2026-12-25 18:00:00", "\"Tonight, 00:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 04:00:00", "2026-12-25 23:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-25 22:00:00", "2026-12-26 04:00:00", "2026-12-26 00:00:00", "\"Tonight, 22:00\"", NULL},
        {"2026-12-26 22:00:00", "2026-12-27 04:00:00", "2026-12-26 00:00:00", NULL, "\"Tomorrow, 22:00\""},
    };
    upcoming_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_change_of_clocks_moves_no_border(ctest_t *test) {
    static const upcoming_case cases[] = {
        {"2027-03-27 22:00:00", "2027-03-28 08:00:00", "2027-03-28 06:59:59", "\"Tonight, 22:00\"", NULL},
        {"2027-03-27 22:00:00", "2027-03-28 08:00:00", "2027-03-28 07:59:59", "\"Tonight, 22:00\"", NULL},
        {"2027-03-27 22:00:00", "2027-03-28 08:00:00", "2027-03-28 08:00:00", NULL, NULL},
        {"2027-03-28 06:59:59", "2027-03-28 10:00:00", "2027-03-27 18:00:00", "\"Tonight, 06:59\"", NULL},
        {"2027-03-28 07:00:00", "2027-03-28 10:00:00", "2027-03-27 18:00:00", NULL, "\"Tomorrow, 07:00\""},
        {"2027-03-28 22:00:00", "2027-03-29 04:00:00", "2027-03-28 06:59:59", NULL, "\"Tomorrow, 22:00\""},
        {"2027-03-28 22:00:00", "2027-03-29 04:00:00", "2027-03-28 07:00:00", "\"Tonight, 22:00\"", NULL},
        {"2027-10-30 22:00:00", "2027-10-31 08:00:00", "2027-10-31 07:59:59", "\"Tonight, 22:00\"", NULL},
        {"2027-10-30 22:00:00", "2027-10-31 08:00:00", "2027-10-31 08:00:00", NULL, NULL},
        {"2027-10-31 06:59:59", "2027-10-31 10:00:00", "2027-10-30 18:00:00", "\"Tonight, 06:59\"", NULL},
        {"2027-10-31 07:00:00", "2027-10-31 10:00:00", "2027-10-30 18:00:00", NULL, "\"Tomorrow, 07:00\""},
        {"2027-10-31 22:00:00", "2027-11-01 04:00:00", "2027-10-31 06:59:59", NULL, "\"Tomorrow, 22:00\""},
        {"2027-10-31 22:00:00", "2027-11-01 04:00:00", "2027-10-31 07:00:00", "\"Tonight, 22:00\"", NULL},
    };
    CHECK_EQ_I64(test, upcoming_local("2027-03-28 07:00:00") - upcoming_local("2027-03-27 22:00:00"), 8 * APART);
    CHECK_EQ_I64(test, upcoming_local("2027-10-31 07:00:00") - upcoming_local("2027-10-30 22:00:00"), 10 * APART);
    upcoming_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_new_year_s_morning_is_still_new_year_s_eve(ctest_t *test) {
    static const upcoming_case cases[] = {
        {"2026-12-31 22:00:00", "2027-01-01 09:00:00", "2027-01-01 00:00:00", "\"Tonight, 22:00\"", NULL},
        {"2026-12-31 22:00:00", "2027-01-01 09:00:00", "2027-01-01 06:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-31 22:00:00", "2027-01-01 09:00:00", "2027-01-01 07:00:00", "\"Tonight, 22:00\"", NULL},
        {"2026-12-31 22:00:00", "2027-01-01 09:00:00", "2027-01-01 08:59:59", "\"Tonight, 22:00\"", NULL},
        {"2026-12-31 22:00:00", "2027-01-01 09:00:00", "2027-01-01 09:00:00", NULL, NULL},
        {"2027-01-01 11:00:00", "2027-01-01 15:00:00", "2026-12-31 23:00:00", NULL, "\"Tomorrow, 11:00\""},
        {"2027-01-01 11:00:00", "2027-01-01 15:00:00", "2027-01-01 07:00:00", "\"Today, 11:00\"", NULL},
        {"2027-01-01 22:00:00", "2027-01-02 04:00:00", "2027-01-01 06:59:59", NULL, "\"Tomorrow, 22:00\""},
        {"2027-01-01 22:00:00", "2027-01-02 04:00:00", "2027-01-01 07:00:00", "\"Tonight, 22:00\"", NULL},
    };
    upcoming_check(test, cases, sizeof cases / sizeof cases[0]);
}

static const char golden_running[] =
    "{\"now_utc\":\"2027-01-01T05:00:00Z\",\"count\":2,\"events\":[{\"name\":\"Long night\",\"start_utc\":\"2026-12-31T20:00:00Z\","
    "\"end_utc\":\"2027-01-01T07:00:00Z\",\"brand\":\"Party Hall\",\"kind\":\"party\",\"sold_out\":false},"
    "{\"name\":\"Brunch\",\"start_utc\":\"2027-01-01T09:00:00Z\",\"end_utc\":\"2027-01-01T13:00:00Z\","
    "\"brand\":\"Party Hall\",\"kind\":\"party\",\"sold_out\":false}]}";

static void t_the_text_of_upcoming_knows_nothing_of_tonight(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, vb_standard());
    CHECK(test, vb_published(1, upcoming_local("2026-12-31 22:00:00"), upcoming_local("2027-01-01 09:00:00"), "Long night"));
    CHECK(test, vb_published(2, upcoming_local("2027-01-01 11:00:00"), upcoming_local("2027-01-01 15:00:00"), "Brunch"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    vb_set_now(upcoming_local("2027-01-01 07:00:00"));
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK_EQ_STR(test, calendar_view_vb_text(), golden_running);
}

static void t_the_days_of_a_full_book_add_up(ctest_t *test) {
    uint64_t today;
    CHECK(test, full_book());
    CHECK(test, upcoming_days(CALENDAR_VIEW_THIS_DAY, 1));
    today = upcoming_left_out() + 1;
    CHECK(test, today > 1 && upcoming_days(CALENDAR_VIEW_LATER_DAYS, 1));
    CHECK_EQ_U64(test, today + upcoming_left_out() + 1, BOOKED);
}

enum { PAGE_ROWS = 10, ID_BYTES = 36 };

static const char id_key[] = "\"id\":\"";

static core_str_t upcoming_last_id(char room[ID_BYTES]) {
    const char *found = NULL;
    for (const char *place = strstr(upcoming_written(), id_key); place != NULL; place = strstr(place + 1, id_key)) found = place;
    if (found == NULL) return (core_str_t){0};
    memcpy(room, found + sizeof id_key - 1, ID_BYTES);
    return (core_str_t){room, ID_BYTES};
}

static calendar_view_upcoming_read upcoming_later(uint32_t before) {
    return (calendar_view_upcoming_read){.calendar = vb_staged(), .scratch = &upcoming_scratch, .now_utc = FIRST_START, .rows = PAGE_ROWS,
                                         .days = CALENDAR_VIEW_LATER_DAYS, .before = before};
}

static bool upcoming_page(uint32_t before) {
    calendar_view_upcoming_read read = upcoming_later(before);
    return calendar_view_upcoming_collect(&read, upcoming_place, sizeof upcoming_place, &upcoming_bytes);
}

static void t_a_list_goes_on_behind_the_row_shown_last(ctest_t *test) {
    char room[ID_BYTES];
    calendar_view_upcoming_read read;
    uint32_t before = 0;
    uint32_t pages = 1;
    CHECK(test, full_book() && upcoming_page(0));
    uint64_t total = upcoming_left_out() + PAGE_ROWS;
    read = upcoming_later(0);
    while (upcoming_left_out() > 0) {
        CHECK(test, calendar_view_upcoming_before(&read, upcoming_last_id(room), &before));
        CHECK_EQ_U64(test, before, pages * 10);
        CHECK(test, upcoming_page(before));
        pages++;
    }
    CHECK_EQ_U64(test, pages, (total + 9) / 10);
    CHECK(test, !calendar_view_upcoming_before(&read, upcoming_last_id(room), &before) && before == 0);
}

static bool upcoming_goes_on(const char *after, uint32_t wanted) {
    calendar_view_upcoming_read read = upcoming_later(0);
    uint32_t before = 99;
    bool found = calendar_view_upcoming_before(&read, core_str_from_cstr(after), &before);
    return found == (wanted > 0) && before == wanted;
}

static bool upcoming_three(void) {
    return nights() && vb_published(3, FIRST_START + 48 * APART, FIRST_START + 54 * APART, "Third") && calendar_view_vb_publish() == EVTEST_OK;
}

static void t_a_row_that_is_gone_starts_the_list_anew(ctest_t *test) {
    CHECK(test, upcoming_three());
    CHECK(test, upcoming_goes_on("e1000000-0000-0000-0000-000000000002", 1));
    CHECK(test, upcoming_goes_on("e1000000-0000-0000-0000-000000000003", 0));
    CHECK(test, upcoming_goes_on("e1000000-0000-0000-0000-000000000001", 0));
    CHECK(test, upcoming_goes_on("e1000000-0000-0000-0000-00000000000", 0));
    CHECK(test, upcoming_goes_on("", 0));
}

static void t_behind_the_last_row_stands_nothing(ctest_t *test) {
    CHECK(test, upcoming_three() && upcoming_page(1));
    CHECK(test, strstr(upcoming_written(), "Third") != NULL && strstr(upcoming_written(), "Odd") == NULL);
    CHECK(test, upcoming_page(2) && upcoming_left_out() == 0);
    CHECK_EQ_STR(test, upcoming_written(), NOT_THERE);
    CHECK(test, upcoming_page(UINT32_MAX) && upcoming_left_out() == 0);
}

static void t_a_question_that_is_not_whole_finds_no_row(ctest_t *test) {
    core_str_t second = core_str_from_cstr("e1000000-0000-0000-0000-000000000002");
    calendar_view_upcoming_read read;
    uint32_t before = 99;
    CHECK(test, upcoming_three());
    read = upcoming_later(0);
    CHECK(test, calendar_view_upcoming_before(&read, second, &before) && before == 1);
    CHECK(test, !calendar_view_upcoming_before(&read, second, NULL));
    CHECK(test, !calendar_view_upcoming_before(NULL, second, &before) && before == 0);
    read.days = CALENDAR_VIEW_FROM_THIS_DAY + 1;
    CHECK(test, !calendar_view_upcoming_before(&read, second, &before));
    read = (calendar_view_upcoming_read){.calendar = vb_staged(), .rows = PAGE_ROWS};
    CHECK(test, !calendar_view_upcoming_before(&read, second, &before));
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
            {"the_start_is_the_hour_alone_in_venue_time", t_the_start_is_the_hour_alone_in_venue_time},
            {"a_night_of_an_earlier_day_says_since_when_it_runs", t_a_night_of_an_earlier_day_says_since_when_it_runs},
            {"the_evening_is_over_when_a_night_of_it_has_ended", t_the_evening_is_over_when_a_night_of_it_has_ended},
            {"two_nights_at_the_same_hour_are_told_apart", t_two_nights_at_the_same_hour_are_told_apart},
            {"a_night_belongs_to_tonight_until_it_ends", t_a_night_belongs_to_tonight_until_it_ends},
            {"a_start_belongs_to_its_own_day_from_seven_on", t_a_start_belongs_to_its_own_day_from_seven_on},
            {"midnight_does_not_part_a_night", t_midnight_does_not_part_a_night},
            {"the_change_of_clocks_moves_no_border", t_the_change_of_clocks_moves_no_border},
            {"new_year_s_morning_is_still_new_year_s_eve", t_new_year_s_morning_is_still_new_year_s_eve},
            {"the_text_of_upcoming_knows_nothing_of_tonight", t_the_text_of_upcoming_knows_nothing_of_tonight},
            {"the_days_of_a_full_book_add_up", t_the_days_of_a_full_book_add_up},
            {"a_list_goes_on_behind_the_row_shown_last", t_a_list_goes_on_behind_the_row_shown_last},
            {"a_row_that_is_gone_starts_the_list_anew", t_a_row_that_is_gone_starts_the_list_anew},
            {"behind_the_last_row_stands_nothing", t_behind_the_last_row_stands_nothing},
            {"a_question_that_is_not_whole_finds_no_row", t_a_question_that_is_not_whole_finds_no_row},
            {"a_full_book_is_collected_and_measured", t_a_full_book_is_collected_and_measured})
