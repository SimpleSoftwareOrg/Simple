#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/editorial/week_text/week_text.h"

enum {
    TEST_ROOM_BYTES = 4096,
    TEST_SENTINEL = 0x5A
};

static char test_room[TEST_ROOM_BYTES + 16];
static char test_words[512];
static char test_long_line[301];
static week_text_event test_many_items[WEEK_TEXT_EVENTS_MAX + 1u];

static week_text_event test_make_event(uint8_t marker, const char *title, post_local_date start, const char *link) {
    week_text_event event = {0};
    event.event_id[0] = marker;
    event.title = core_str_from_cstr(title);
    event.start = start;
    if (link != NULL) {
        event.link = core_str_from_cstr(link);
    }
    return event;
}

static week_text_ask test_base_ask(post_local_date first_day, const week_text_event *events, size_t count) {
    week_text_ask ask = {
        .first_day = first_day,
        .events = events,
        .event_count = count,
        .language = POST_LANG_EN,
        .service = CHANNELS_SERVICE_BROADCAST
    };
    return ask;
}

static week_text_outcome test_run_outcome(const week_text_ask *ask, size_t cap) {
    week_text_out out = {.text = test_room, .cap = cap};
    memset(test_room, TEST_SENTINEL, sizeof test_room);
    return week_text_build(ask, &out);
}

static week_text_out test_run_build(const week_text_ask *ask, size_t cap) {
    week_text_out out = {.text = test_room, .cap = cap};
    memset(test_room, TEST_SENTINEL, sizeof test_room);
    (void)week_text_build(ask, &out);
    return out;
}

static void test_check_text(ctest_t *test, const week_text_out *out, const char *expected) {
    CHECK_EQ_I64(test, out->outcome, WEEK_TEXT_OK);
    CHECK_EQ_MEM(test, out->text, out->used, expected, strlen(expected));
    CHECK_EQ_U64(test, (unsigned char)test_room[out->cap], TEST_SENTINEL);
}

static void test_check_words(ctest_t *test, const week_text_out *out, const char *expected) {
    posting_view_buf buf = {.data = test_words, .cap = sizeof test_words};
    week_text_say_refusal(&buf, out);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, test_words, buf.used, expected, strlen(expected));
}

static void t_week_text_one_event(ctest_t *test) {
    week_text_event items[1];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Lantern Night",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22, .minute = 0},
                               "https://venue.example/lantern");
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 1u);
    ask.opening = core_str_from_cstr("This week");
    ask.closing = core_str_from_cstr("See you there");
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out, "This week\n\nFriday, 8 January\n22:00 Lantern Night\n\nSee you there");
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_FULL);
    CHECK_EQ_U64(test, out.event_count, 1u);
    ask.with_links = 1u;
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out,
                    "This week\n\nFriday, 8 January\n22:00 Lantern Night\nhttps://venue.example/lantern\n\nSee you there");
}

static void t_week_text_three_on_one_day(ctest_t *test) {
    week_text_event items[3];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(2u, "Late Brass",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 23, .minute = 15}, NULL);
    items[1] = test_make_event(3u, "Beta Set",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 20, .minute = 0}, NULL);
    items[2] = test_make_event(1u, "Alpha Set",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 20, .minute = 0}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 3u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out, "Friday, 8 January\n20:00 Alpha Set\n20:00 Beta Set\n23:15 Late Brass");
    CHECK_EQ_U64(test, out.event_count, 3u);
}

static void t_week_text_after_midnight_and_edges(ctest_t *test) {
    week_text_event items[4];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Last Week End",
                               (post_local_date){.year = 2027, .month = 1, .day = 4, .hour = 5, .minute = 59}, NULL);
    items[1] = test_make_event(2u, "Early Morning",
                               (post_local_date){.year = 2027, .month = 1, .day = 4, .hour = 6, .minute = 0}, NULL);
    items[2] = test_make_event(3u, "After the Songs",
                               (post_local_date){.year = 2027, .month = 1, .day = 10, .hour = 0, .minute = 30}, NULL);
    items[3] = test_make_event(4u, "Closing Hour",
                               (post_local_date){.year = 2027, .month = 1, .day = 11, .hour = 5, .minute = 59}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 4u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out,
                    "Monday, 4 January\n06:00 Early Morning\n\nSaturday, 9 January\n00:30 (Sun) After the Songs\n\n"
                    "Sunday, 10 January\n05:59 (Mon) Closing Hour");
    CHECK_EQ_U64(test, out.event_count, 3u);
}

static void t_week_text_next_monday_six_excluded(ctest_t *test) {
    week_text_event items[2];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Winter Songs",
                               (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 21, .minute = 0}, NULL);
    items[1] = test_make_event(2u, "Next Week Dawn",
                               (post_local_date){.year = 2027, .month = 1, .day = 11, .hour = 6, .minute = 0}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 2u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out, "Saturday, 9 January\n21:00 Winter Songs");
    CHECK_EQ_U64(test, out.event_count, 1u);
}

static void t_week_text_dst_spring_and_fall(ctest_t *test) {
    week_text_event spring[2];
    week_text_event fall[2];
    week_text_ask ask;
    week_text_out out;
    spring[0] = test_make_event(1u, "Spring Night",
                                (post_local_date){.year = 2026, .month = 3, .day = 28, .hour = 23, .minute = 0}, NULL);
    spring[1] = test_make_event(2u, "Spring After",
                                (post_local_date){.year = 2026, .month = 3, .day = 29, .hour = 4, .minute = 30}, NULL);
    ask = test_base_ask((post_local_date){.year = 2026, .month = 3, .day = 23}, spring, 2u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out, "Saturday, 28 March\n23:00 Spring Night\n04:30 (Sun) Spring After");
    fall[0] = test_make_event(3u, "Autumn Night",
                              (post_local_date){.year = 2026, .month = 10, .day = 24, .hour = 22, .minute = 0}, NULL);
    fall[1] = test_make_event(4u, "Autumn After",
                              (post_local_date){.year = 2026, .month = 10, .day = 25, .hour = 3, .minute = 15}, NULL);
    ask = test_base_ask((post_local_date){.year = 2026, .month = 10, .day = 19}, fall, 2u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out, "Saturday, 24 October\n22:00 Autumn Night\n03:15 (Sun) Autumn After");
}

static void t_week_text_new_year_en_and_bg(ctest_t *test) {
    week_text_event items[3];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Year End",
                               (post_local_date){.year = 2026, .month = 12, .day = 31, .hour = 22, .minute = 0}, NULL);
    items[1] = test_make_event(2u, "Midnight Bells",
                               (post_local_date){.year = 2027, .month = 1, .day = 1, .hour = 0, .minute = 30}, NULL);
    items[2] = test_make_event(3u, "First Sunday",
                               (post_local_date){.year = 2027, .month = 1, .day = 4, .hour = 5, .minute = 59}, NULL);
    ask = test_base_ask((post_local_date){.year = 2026, .month = 12, .day = 28}, items, 3u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out,
                    "Thursday, 31 December\n22:00 Year End\n00:30 (Fri) Midnight Bells\n\nSunday, 3 January\n05:59 (Mon) First Sunday");
    ask.language = POST_LANG_BG;
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    test_check_text(test, &out,
                    "\xD0\xA7\xD0\xB5\xD1\x82\xD0\xB2\xD1\x8A\xD1\x80\xD1\x82\xD1\x8A\xD0\xBA, 31 "
                    "\xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8\n"
                    "22:00 Year End\n00:30 (\xD0\x9F\xD0\xB5\xD1\x82) Midnight Bells\n\n"
                    "\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB5\xD0\xBB\xD1\x8F, 3 "
                    "\xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8\n05:59 (\xD0\x9F\xD0\xBE\xD0\xBD) First Sunday");
}

static void t_week_text_short_form_names_the_own_day(ctest_t *test) {
    static const char expected[] = "Fri 8 Jan 22:00 Lantern Night\nSat 9 Jan 00:30 After the Songs\nSat 9 Jan 21:00 Winter Songs";
    week_text_event items[3];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Lantern Night",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22, .minute = 0}, NULL);
    items[1] = test_make_event(2u, "After the Songs",
                               (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 0, .minute = 30}, NULL);
    items[2] = test_make_event(3u, "Winter Songs",
                               (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 21, .minute = 0}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 3u);
    ask.text_max_units = (uint32_t)(sizeof expected - 1u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_SHORT);
    test_check_text(test, &out, expected);
}

static void t_week_text_all_places_and_one_more(ctest_t *test) {
    week_text_ask ask;
    week_text_out out;
    size_t index;
    for (index = 0u; index < WEEK_TEXT_EVENTS_MAX + 1u; index++) {
        test_many_items[index] = test_make_event(
            (uint8_t)(index + 1u), "Night",
            (post_local_date){.year = 2027, .month = 1, .day = 4, .hour = 18, .minute = 0}, NULL);
    }
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, test_many_items, WEEK_TEXT_EVENTS_MAX);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    CHECK_EQ_U64(test, out.event_count, WEEK_TEXT_EVENTS_MAX);
    CHECK_EQ_U64(test, out.used, 18u + WEEK_TEXT_EVENTS_MAX * 11u + WEEK_TEXT_EVENTS_MAX - 1u);
    ask.event_count = WEEK_TEXT_EVENTS_MAX + 1u;
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_TOO_MANY_EVENTS);
    test_check_words(test, &out, "More than 128 events were given; at most 128 fit in one round-up.");
}

static void t_week_text_empty_and_cancelled(ctest_t *test) {
    week_text_event items[2];
    week_text_ask ask;
    week_text_out out;
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, NULL, 0u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_EMPTY);
    CHECK_EQ_U64(test, out.cancelled, 0u);
    test_check_words(test, &out, "There are no events in this week.");
    items[0] = test_make_event(1u, "Cancelled One",
                               (post_local_date){.year = 2027, .month = 1, .day = 5, .hour = 21, .minute = 0}, NULL);
    items[0].is_cancelled = 1u;
    items[1] = test_make_event(2u, "Cancelled Two",
                               (post_local_date){.year = 2027, .month = 1, .day = 6, .hour = 21, .minute = 0}, NULL);
    items[1].is_cancelled = 1u;
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 2u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_EMPTY);
    CHECK_EQ_U64(test, out.cancelled, 2u);
    test_check_words(test, &out, "There are no events left in this week (2 cancelled).");
}

static void t_week_text_duplicate_id_refused(ctest_t *test) {
    week_text_event items[2];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(7u, "First",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 21, .minute = 0}, NULL);
    items[1] = test_make_event(7u, "Second",
                               (post_local_date){.year = 2027, .month = 1, .day = 20, .hour = 21, .minute = 0}, NULL);
    items[1].is_cancelled = 1u;
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 2u);
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_DUPLICATE_ID);
    test_check_words(test, &out, "Two events have the same id.");
}

static void t_week_text_bad_text_and_lines(ctest_t *test) {
    week_text_event items[1];
    week_text_ask ask;
    memset(test_long_line, 'a', sizeof test_long_line);
    items[0] = test_make_event(1u, "", (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 21}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 1u);
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_NO_TITLE);
    items[0].title = core_str_from_cstr("Line\nBreak");
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_BAD_TEXT);
    items[0].title = core_str_from_cstr("Bad\xFF");
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_BAD_TEXT);
    items[0].title = core_str_from_cstr("Zero\xE2\x80\x8BWidth");
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_BAD_TEXT);
    items[0].title = core_str_from_cstr("Clean");
    ask.opening = (core_str_t){test_long_line, 300u};
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_OK);
    ask.opening = (core_str_t){test_long_line, 301u};
    CHECK_EQ_I64(test, test_run_outcome(&ask, TEST_ROOM_BYTES), WEEK_TEXT_LINE_TOO_LONG);
}

static void t_week_text_other_refusals(ctest_t *test) {
    week_text_event items[1];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Evening",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 1u);
    ask.language = 9u;
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_BAD_LANGUAGE);
    test_check_words(test, &out, "The language is not supported; use English or Bulgarian.");
    ask.language = POST_LANG_EN;
    out = test_run_build(&ask, 30u);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_NO_SPACE);
    CHECK_EQ_U64(test, (unsigned char)test_room[30], TEST_SENTINEL);
    out = test_run_build(&ask, 31u);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    ask.first_day.month = 13u;
    CHECK_EQ_I64(test, test_run_build(&ask, TEST_ROOM_BYTES).outcome, WEEK_TEXT_BAD_DATE);
    CHECK_EQ_I64(test, week_text_build(NULL, &out), WEEK_TEXT_BAD_ARG);
}

static void t_week_text_say_too_long_ways(ctest_t *test) {
    week_text_event items[1];
    week_text_ask ask;
    week_text_out out;
    items[0] = test_make_event(1u, "Lantern Night",
                               (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    ask = test_base_ask((post_local_date){.year = 2027, .month = 1, .day = 4}, items, 1u);
    ask.text_max_units = 40u;
    ask.caption_max_units = 20u;
    ask.with_picture = 1u;
    ask.opening = core_str_from_cstr("Hi");
    ask.closing = core_str_from_cstr("Bye");
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, out.over_by, 16u);
    test_check_words(test, &out,
                     "The text is 16 signs over the 20 that this channel takes with a picture. "
                     "Leave out the opening or the closing line, or send it without a picture.");
    ask.opening = (core_str_t){0};
    ask.closing = (core_str_t){0};
    ask.with_picture = 0u;
    ask.text_max_units = 20u;
    out = test_run_build(&ask, TEST_ROOM_BYTES);
    CHECK_EQ_U64(test, out.over_by, 9u);
    test_check_words(test, &out,
                     "The text is 9 signs over the 20 that this channel takes. Shorten the event titles.");
}

static void t_week_text_say_more_refusals(ctest_t *test) {
    week_text_out out = {.outcome = WEEK_TEXT_TOO_LONG, .limit = 20u, .over_by = 1u, .has_opening = 1u};
    test_check_words(test, &out,
                     "The text is 1 sign over the 20 that this channel takes. Leave out the opening line.");
    out = (week_text_out){.outcome = WEEK_TEXT_TOO_LONG, .limit = 20u, .over_by = 3u,
                          .has_closing = 1u, .picture_open = 1u};
    test_check_words(test, &out,
                     "The text is 3 signs over the 20 that this channel takes with a picture. "
                     "Leave out the closing line, or send it without a picture.");
    out = (week_text_out){.outcome = WEEK_TEXT_TOO_LONG, .limit = 20u, .over_by = 2u, .picture_open = 1u};
    test_check_words(test, &out,
                     "The text is 2 signs over the 20 that this channel takes with a picture. "
                     "Send it without a picture.");
    out = (week_text_out){.outcome = WEEK_TEXT_BAD_TEXT};
    test_check_words(test, &out,
                     "A title, line, or link is not valid UTF-8 or has a line break or an unseen sign.");
    out = (week_text_out){.outcome = WEEK_TEXT_LINE_TOO_LONG};
    test_check_words(test, &out, "The opening or closing line is longer than 300 bytes.");
    out = (week_text_out){.outcome = WEEK_TEXT_NO_TITLE};
    test_check_words(test, &out, "An event in this week has no title.");
    out = (week_text_out){.outcome = WEEK_TEXT_NO_SPACE};
    test_check_words(test, &out, "The output room is too small for the text.");
    out = (week_text_out){.outcome = WEEK_TEXT_BAD_DATE};
    test_check_words(test, &out, "A date or time in the request is not valid.");
    out = (week_text_out){.outcome = WEEK_TEXT_BAD_ARG};
    test_check_words(test, &out, "The request is missing a required value.");
}

CTEST_SUITE("week_text",
            {"one_event", t_week_text_one_event},
            {"three_on_one_day", t_week_text_three_on_one_day},
            {"after_midnight_and_edges", t_week_text_after_midnight_and_edges},
            {"next_monday_six_excluded", t_week_text_next_monday_six_excluded},
            {"dst_spring_and_fall", t_week_text_dst_spring_and_fall},
            {"new_year_en_and_bg", t_week_text_new_year_en_and_bg},
            {"short_form_names_the_own_day", t_week_text_short_form_names_the_own_day},
            {"all_places_and_one_more", t_week_text_all_places_and_one_more},
            {"empty_and_cancelled", t_week_text_empty_and_cancelled},
            {"duplicate_id_refused", t_week_text_duplicate_id_refused},
            {"bad_text_and_lines", t_week_text_bad_text_and_lines},
            {"other_refusals", t_week_text_other_refusals},
            {"say_too_long_ways", t_week_text_say_too_long_ways},
            {"say_more_refusals", t_week_text_say_more_refusals})
