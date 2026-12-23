#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

enum {
    TIME_TITLE = 1,
    TIME_DATE = 2,
    TIME_LONG = 1
};

typedef struct time_row {
    draft_form_kit_when utc;
    const char *short_line;
    const char *english;
    const char *bulgarian;
} time_row;

static const time_row time_rows[] = {
    {{2026, 1, 9, 20, 0}, "9.01 | 22:00", "Fri, 09 Jan 2026, 22:00", "Пет, 09 яну 2026, 22:00"},
    {{2026, 7, 4, 19, 5}, "4.07 | 22:05", "Sat, 04 Jul 2026, 22:05", "Съб, 04 юли 2026, 22:05"},
    {{2026, 12, 31, 22, 0}, "1.01 | 00:00", "Fri, 01 Jan 2027, 00:00", "Пет, 01 яну 2027, 00:00"},
    {{2026, 11, 14, 21, 30}, "14.11 | 23:30", "Sat, 14 Nov 2026, 23:30", "Съб, 14 ное 2026, 23:30"},
    {{2026, 3, 29, 0, 59}, "29.03 | 02:59", "Sun, 29 Mar 2026, 02:59", "Нед, 29 мар 2026, 02:59"},
    {{2026, 3, 29, 1, 0}, "29.03 | 04:00", "Sun, 29 Mar 2026, 04:00", "Нед, 29 мар 2026, 04:00"},
    {{2026, 10, 25, 0, 30}, "25.10 | 03:30", "Sun, 25 Oct 2026, 03:30", "Нед, 25 окт 2026, 03:30"},
    {{2026, 10, 25, 1, 30}, "25.10 | 03:30", "Sun, 25 Oct 2026, 03:30", "Нед, 25 окт 2026, 03:30"},
    {{2026, 10, 25, 2, 0}, "25.10 | 04:00", "Sun, 25 Oct 2026, 04:00", "Нед, 25 окт 2026, 04:00"}
};

static void test_the_date_line_is_the_local_time(ctest_t *test) {
    for (size_t index = 0; index < sizeof time_rows / sizeof time_rows[0]; index++) {
        draft_form_kit_open(TIME_DATE);
        draft_form_kit_now.event.start_utc = draft_form_kit_utc(time_rows[index].utc);
        draft_form_kit_text_is(test, time_rows[index].short_line);
        draft_form_kit_now.form.date_style = TIME_LONG;
        draft_form_kit_text_is(test, time_rows[index].english);
        draft_form_kit_two_languages("bg", "\0\0");
        draft_form_kit_text_is(test, time_rows[index].bulgarian);
    }
}

static void test_the_end_is_never_written(ctest_t *test) {
    draft_form_kit_open(TIME_DATE | TIME_TITLE);
    draft_form_kit_now.event.start_utc = draft_form_kit_utc((draft_form_kit_when){2026, 11, 14, 21, 0});
    draft_form_kit_now.event.end_utc = draft_form_kit_utc((draft_form_kit_when){2026, 11, 15, 3, 0});
    draft_form_kit_text_is(test, "14.11 | 23:00\nLantern Night");
    draft_form_kit_now.event.end_utc = 0;
    draft_form_kit_text_is(test, "14.11 | 23:00\nLantern Night");
}

static void test_no_draft_with_a_wrong_hour(ctest_t *test) {
    draft_form_kit_open(TIME_DATE | TIME_TITLE);
    draft_form_kit_now.request.zone = NULL;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, 0u);
    draft_form_kit_now.request.zone = &draft_form_kit_now.zone;
    draft_form_kit_now.zone.dst_end_month = 13u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
    draft_form_kit_now.zone.dst_end_month = 10u;
    draft_form_kit_now.event.start_utc = INT64_MAX;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
    draft_form_kit_now.event.start_utc = -7201;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
    draft_form_kit_open(TIME_DATE);
    draft_form_kit_now.event.has_core = 0;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
}

static void test_a_form_waits_for_the_zone_with_and_without_a_date(ctest_t *test) {
    draft_form_kit_open(TIME_TITLE);
    draft_form_kit_now.request.zone = NULL;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_NO_TIME);
    draft_form_kit_now.request.form = NULL;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
}

CTEST_SUITE("draft_form_time",
            {"the_date_line_is_the_local_time", test_the_date_line_is_the_local_time},
            {"the_end_is_never_written", test_the_end_is_never_written},
            {"no_draft_with_a_wrong_hour", test_no_draft_with_a_wrong_hour},
            {"a_form_waits_for_the_zone_with_and_without_a_date",
             test_a_form_waits_for_the_zone_with_and_without_a_date})
