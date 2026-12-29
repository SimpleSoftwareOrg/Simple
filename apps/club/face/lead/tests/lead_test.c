#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "ctest/ctest.h"

static lead_facts lead_test_facts;
static char lead_test_room[LEAD_LINE_BYTES];
static char lead_test_long_a[5001];
static char lead_test_long_b[5001];

static core_str_t lead_test_str(const char *text) {
    return core_str_from_cstr(text);
}

static void lead_test_reset(void) {
    memset(&lead_test_facts, 0, sizeof lead_test_facts);
    memset(lead_test_room, 0x5A, sizeof lead_test_room);
    lead_test_facts.events_known = true;
}

static void lead_test_set_event(const char *name, const char *from, const char *until, bool running) {
    lead_test_facts.event.name = lead_test_str(name);
    lead_test_facts.event.from = lead_test_str(from);
    lead_test_facts.event.until = lead_test_str(until);
    lead_test_facts.event.is_running = running;
}

static void lead_test_set_shift(uint8_t state, const char *place, const char *from, const char *until) {
    lead_test_facts.shift.state = state;
    lead_test_facts.shift.place = lead_test_str(place);
    lead_test_facts.shift.from = lead_test_str(from);
    lead_test_facts.shift.until = lead_test_str(until);
}

static const char *lead_test_call_name(void) {
    core_str_t text = lead_put_name(&lead_test_facts, lead_test_room);
    return text.len > 0 ? text.ptr : "";
}

static const char *lead_test_call_when(void) {
    core_str_t text = lead_put_when(&lead_test_facts, lead_test_room);
    return text.len > 0 ? text.ptr : "";
}

static const char *lead_test_call_opens(void) {
    core_str_t text = lead_put_opens(&lead_test_facts, lead_test_room);
    return text.len > 0 ? text.ptr : "";
}

static const char *lead_test_call_first(void) {
    core_str_t text = lead_put_first(&lead_test_facts, lead_test_room);
    return text.len > 0 ? text.ptr : "";
}

static const char *lead_test_call_second(void) {
    core_str_t text = lead_put_second(&lead_test_facts, lead_test_room);
    return text.len > 0 ? text.ptr : "";
}

static void lead_test_expect_refused(ctest_t *test) {
    CHECK_EQ_U64(test, lead_put_name(&lead_test_facts, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");
    CHECK_EQ_U64(test, lead_put_when(&lead_test_facts, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");
    CHECK_EQ_U64(test, lead_put_opens(&lead_test_facts, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");
    CHECK_EQ_U64(test, lead_put_first(&lead_test_facts, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");
    CHECK_EQ_U64(test, lead_put_second(&lead_test_facts, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");
}

static void lead_test_t_running_table_rows(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Lantern Night", "22:00", "05:00", true);
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "22:00", "05:00");
    CHECK_EQ_STR(test, lead_test_call_name(), "Lantern Night");
    CHECK_EQ_STR(test, lead_test_call_first(), "Open until 05:00.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "01:00", "05:00");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_OVER, "Bar 2", "22:00", "01:00");
    CHECK_EQ_STR(test, lead_test_call_second(), "Your shift is over.");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_second(), "You do not work tonight.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_second(), "");
}

static void lead_test_t_before_table_rows(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Lantern Night", "22:00", "05:00", false);
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "01:00", "05:00");
    CHECK_EQ_STR(test, lead_test_call_name(), "Lantern Night");
    CHECK_EQ_STR(test, lead_test_call_first(), "Tonight, 22:00 to 05:00.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_first(), "Tonight, 22:00 to 05:00.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You do not work tonight.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_second(), "");
}

static void lead_test_t_empty_over_and_next(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    CHECK_EQ_STR(test, lead_test_call_name(), "");
    CHECK_EQ_STR(test, lead_test_call_first(), "No event tonight.");
    CHECK_EQ_STR(test, lead_test_call_second(), "Next: Paper Boats, Fri 22 January.");

    lead_test_facts.next.name = lead_test_str("");
    lead_test_facts.next.day_words = lead_test_str("");
    CHECK_EQ_STR(test, lead_test_call_second(), "");

    lead_test_facts.over = 1;
    CHECK_EQ_STR(test, lead_test_call_first(), "The event of tonight is over.");

    lead_test_facts.over = 2;
    CHECK_EQ_STR(test, lead_test_call_first(), "The events of tonight are over.");
}

static void lead_test_t_shift_replaces_next_and_calendar_failed(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    CHECK_EQ_STR(test, lead_test_call_first(), "No event tonight.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, 22:00 to 02:00.");

    lead_test_facts.events_known = false;
    lead_test_facts.shift.other = lead_test_str("Hidden Hall");
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "22:00", "05:00");
    CHECK_EQ_STR(test, lead_test_call_name(), "");
    CHECK_EQ_STR(test, lead_test_call_first(), "The events of tonight could not be read just now. Load the page again.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_first(), "The events of tonight could not be read just now. Load the page again.");
    CHECK_EQ_STR(test, lead_test_call_second(), "");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_STR(test, lead_test_call_second(), "");
}

static void lead_test_t_left_out_parts_events(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Lantern Night", "22:00", "", true);
    CHECK_EQ_STR(test, lead_test_call_first(), "Open now.");

    lead_test_facts.event.is_running = false;
    CHECK_EQ_STR(test, lead_test_call_first(), "Tonight from 22:00.");

    lead_test_set_event("Lantern Night", "", "05:00", false);
    CHECK_EQ_STR(test, lead_test_call_first(), "Tonight until 05:00.");

    lead_test_set_event("Lantern Night", "\n\xE2\x80\xAE", " \t ", false);
    CHECK_EQ_STR(test, lead_test_call_first(), "Tonight.");
}

static void lead_test_t_left_out_parts_shift(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Lantern Night", "22:00", "05:00", true);
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "", "", "05:00");
    CHECK_EQ_STR(test, lead_test_call_second(), "You work until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "", "01:00", "05:00");
    CHECK_EQ_STR(test, lead_test_call_second(), "You work 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "", "");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "\n", "\xE2\x80\xAE", " ");
    CHECK_EQ_STR(test, lead_test_call_second(), "You work tonight.");
}

static void lead_test_t_left_out_parts_next(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("");
    CHECK_EQ_STR(test, lead_test_call_second(), "Next: Paper Boats.");

    lead_test_facts.next.name = lead_test_str("\xE2\x80\xAE");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    CHECK_EQ_STR(test, lead_test_call_second(), "Next: Fri 22 January.");
}

static void lead_test_t_other_event_and_more(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Paper Boats", "23:00", "06:00", true);
    lead_test_facts.more = 1;
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "23:00", "06:00");
    CHECK_EQ_STR(test, lead_test_call_name(), "Paper Boats");
    CHECK_EQ_STR(test, lead_test_call_first(), "Open until 06:00. One more event tonight.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, until 06:00.");

    lead_test_set_event("Lantern Night", "22:00", "05:00", true);
    lead_test_facts.more = 3;
    lead_test_facts.shift.other = lead_test_str("Paper Boats");
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    CHECK_EQ_STR(test, lead_test_call_first(), "Open until 05:00. 3 more events tonight.");
    CHECK_EQ_STR(test, lead_test_call_second(), "You: Bar 2, 22:00 to 02:00, at Paper Boats.");

    lead_test_facts.more = 0;
    CHECK_EQ_STR(test, lead_test_call_first(), "Open until 05:00.");
}

static void lead_test_check_no_do_not_work(ctest_t *test, uint8_t state) {
    lead_test_set_shift(state, "Bar 2", "01:00", "05:00");
    CHECK(test, strstr(lead_test_call_second(), "do not work") == NULL);
}

static void lead_test_t_unknown_states_never_say_none(ctest_t *test) {
    for (uint32_t value = 0; value <= 255u; value++) {
        uint8_t state = (uint8_t)value;
        if (state != 0 && state < 5u) continue;
        lead_test_reset();
        lead_test_set_event("Lantern Night", "22:00", "05:00", true);
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.event.is_running = false;
        lead_test_check_no_do_not_work(test, state);
        lead_test_set_event("", "", "", false);
        lead_test_facts.over = 1;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.over = 0;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.events_known = false;
        lead_test_check_no_do_not_work(test, state);
    }
}

static void lead_test_t_name_lengths_and_cleaning(ctest_t *test) {
    memset(lead_test_long_a, 'a', 5000);
    lead_test_long_a[5000] = '\0';
    lead_test_reset();
    lead_test_set_event("", "22:00", "05:00", false);
    CHECK_EQ_STR(test, lead_test_call_name(), "");

    lead_test_facts.event.name = (core_str_t){lead_test_long_a, 199};
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 199);
    CHECK(test, strstr(lead_test_room, "\xE2\x80\xA6") == NULL);

    lead_test_facts.event.name = (core_str_t){lead_test_long_a, 200};
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 199);
    CHECK_EQ_STR(test, lead_test_room + 196, "\xE2\x80\xA6");

    lead_test_facts.event.name = (core_str_t){lead_test_long_a, 5000};
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 199);
    CHECK_EQ_STR(test, lead_test_room + 196, "\xE2\x80\xA6");

    lead_test_set_event(" \nLantern\r\n\t\xE2\x80\xAE" "Night\x7F ", "22:00", "05:00", false);
    CHECK_EQ_STR(test, lead_test_call_name(), "Lantern Night");
}

static void lead_test_t_cyrillic_border(ctest_t *test) {
    size_t offset = 0;
    while (offset + 2u <= 200u) {
        lead_test_long_b[offset] = (char)0xD0;
        lead_test_long_b[offset + 1u] = (char)0x94;
        offset += 2u;
    }
    lead_test_long_b[offset] = '\0';
    lead_test_reset();
    lead_test_set_event(lead_test_long_b, "22:00", "05:00", false);
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 199);
    CHECK_EQ_STR(test, lead_test_room + 196, "\xE2\x80\xA6");
}

static void lead_test_t_emoji_border(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("", "22:00", "05:00", false);
    memset(lead_test_long_a, 'x', 194);
    memcpy(lead_test_long_a + 194,
           "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6", 25);
    lead_test_long_a[219] = '\0';
    lead_test_facts.event.name = (core_str_t){lead_test_long_a, 219};
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 197);
    CHECK_EQ_STR(test, lead_test_room + 194, "\xE2\x80\xA6");

    memset(lead_test_long_a, 'z', 192);
    memcpy(lead_test_long_a + 192, "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD", 8);
    lead_test_long_a[200] = '\0';
    lead_test_facts.event.name = (core_str_t){lead_test_long_a, 200};
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 195);
    CHECK_EQ_STR(test, lead_test_room + 192, "\xE2\x80\xA6");
}

static void lead_test_t_long_names_keep_times_and_stop(ctest_t *test) {
    const char *second = NULL;
    memset(lead_test_long_a, 'q', 5000);
    lead_test_long_a[5000] = '\0';
    lead_test_reset();
    lead_test_set_event("Lantern Night", "22:00", "05:00", true);
    lead_test_facts.shift.other = (core_str_t){lead_test_long_a, 5000};
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    second = lead_test_call_second();
    CHECK(test, core_str_starts_with(lead_test_str(second), lead_test_str("You: Bar 2, 22:00 to 02:00, at ")));
    CHECK_EQ_STR(test, second + strlen(second) - 4, "\xE2\x80\xA6.");

    lead_test_reset();
    lead_test_facts.next.name = (core_str_t){lead_test_long_a, 5000};
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    second = lead_test_call_second();
    CHECK(test, core_str_starts_with(lead_test_str(second), lead_test_str("Next: ")));
    CHECK_EQ_STR(test, second + strlen(second) - 20, "\xE2\x80\xA6, Fri 22 January.");
}

static void lead_test_t_long_line_never_cuts_other_cell(ctest_t *test) {
    const char *second = NULL;
    memset(lead_test_long_a, 'm', 5000);
    lead_test_long_a[5000] = '\0';
    memset(lead_test_long_b, 'p', 5000);
    lead_test_long_b[5000] = '\0';
    lead_test_reset();
    lead_test_set_event(lead_test_long_a, "22:00", "05:00", true);
    lead_test_facts.more = 2;
    lead_test_facts.shift.other = (core_str_t){lead_test_long_b, 5000};
    lead_test_set_shift(LEAD_SHIFT_BEFORE, lead_test_long_a, "22:00", "02:00");
    CHECK_EQ_U64(test, strlen(lead_test_call_name()), 199);
    CHECK_EQ_STR(test, lead_test_call_first(), "Open until 05:00. 2 more events tonight.");
    second = lead_test_call_second();
    CHECK(test, strstr(second, ", 22:00 to 02:00, at ") != NULL);
    CHECK_EQ_STR(test, second + strlen(second) - 4, "\xE2\x80\xA6.");
}

static void lead_test_t_when_and_opens_countdown(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Velvet Saturday", "22:00", "05:00", false);
    lead_test_facts.event.day_words = lead_test_str("Saturday 16 January");
    lead_test_facts.event.has_clock = true;
    lead_test_facts.event.start_utc = 1800129600;
    lead_test_facts.event.now_utc = 1800120000;
    CHECK_EQ_STR(test, lead_test_call_when(), "Saturday 16 January, 22:00 to 05:00");
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 2 h 40 min");
    lead_test_facts.event.now_utc = 1800122400;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 2 h");
    lead_test_facts.event.now_utc = 1800127200;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 40 min");
    lead_test_facts.event.now_utc = 1800129540;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 1 min");
    lead_test_facts.event.now_utc = 1800129541;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens now");
}

static void lead_test_t_opens_edges_and_more(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Velvet Saturday", "22:00", "05:00", false);
    lead_test_facts.event.day_words = lead_test_str("Saturday 16 January");
    lead_test_facts.event.has_clock = true;
    lead_test_facts.event.start_utc = 1800129600;
    lead_test_facts.event.now_utc = 1800129600;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Open until 05:00");
    lead_test_facts.event.until = lead_test_str("");
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens now");
    lead_test_facts.event.now_utc = 1800129600 - 86400;
    CHECK_EQ_STR(test, lead_test_call_opens(), "");
    lead_test_facts.event.now_utc = 1800129600 - 86399;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 23 h 59 min");
    lead_test_facts.more = 1;
    lead_test_facts.event.now_utc = 1800120000;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 2 h 40 min. One more event tonight.");
    lead_test_facts.more = 2;
    CHECK_EQ_STR(test, lead_test_call_opens(), "Opens in 2 h 40 min. 2 more events tonight.");
}

static void lead_test_t_when_earlier_running(ctest_t *test) {
    lead_test_reset();
    lead_test_set_event("Paper Moon", "22:00", "09:00", true);
    lead_test_facts.event.is_earlier = true;
    lead_test_facts.event.day_words = lead_test_str("Saturday 16 January");
    CHECK_EQ_STR(test, lead_test_call_when(), "Since Saturday 16 January, 22:00");
    CHECK_EQ_STR(test, lead_test_call_opens(), "Open until 09:00");
}

static void lead_test_t_when_next_and_cancelled(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Lanterns");
    lead_test_facts.next.full_day = lead_test_str("Friday 22 January");
    lead_test_facts.next.from = lead_test_str("21:30");
    lead_test_facts.next.until = lead_test_str("03:00");
    lead_test_facts.next.has_full = true;
    CHECK_EQ_STR(test, lead_test_call_name(), "Paper Lanterns");
    CHECK_EQ_STR(test, lead_test_call_when(), "No event tonight. Next: Friday 22 January, 21:30 to 03:00");
    CHECK_EQ_STR(test, lead_test_call_opens(), "");
    CHECK_EQ_STR(test, lead_test_call_second(), "");
    lead_test_facts.next.until = lead_test_str("");
    CHECK_EQ_STR(test, lead_test_call_when(), "No event tonight. Next: Friday 22 January, 21:30");
    lead_test_facts.cancelled_name = lead_test_str("Velvet Saturday");
    CHECK_EQ_STR(test, lead_test_call_when(), "Velvet Saturday is cancelled. Next: Friday 22 January, 21:30");
    lead_test_facts.over = 1;
    CHECK_EQ_STR(test, lead_test_call_when(), "The event of tonight is over. Next: Friday 22 January, 21:30");
    lead_test_facts.over = 2;
    CHECK_EQ_STR(test, lead_test_call_when(), "The events of tonight are over. Next: Friday 22 January, 21:30");
    lead_test_facts.events_known = false;
    CHECK_EQ_STR(test, lead_test_call_when(), "The events of tonight could not be read just now.");
    CHECK_EQ_STR(test, lead_test_call_name(), "");
}

static void lead_test_t_null_and_utf8_refusals(ctest_t *test) {
    CHECK_EQ_U64(test, lead_put_name(NULL, NULL).len, 0);
    CHECK_EQ_U64(test, lead_put_first(NULL, NULL).len, 0);
    CHECK_EQ_U64(test, lead_put_second(NULL, NULL).len, 0);
    lead_test_reset();
    CHECK_EQ_U64(test, lead_put_name(&lead_test_facts, NULL).len, 0);
    CHECK_EQ_U64(test, lead_put_first(NULL, lead_test_room).len, 0);
    CHECK_EQ_STR(test, lead_test_room, "");

    lead_test_reset();
    lead_test_set_event("Bad\xFFName", "22:00", "05:00", false);
    lead_test_expect_refused(test);

    lead_test_reset();
    lead_test_facts.shift.other = lead_test_str("Bad\xFFOther");
    lead_test_expect_refused(test);

    lead_test_reset();
    lead_test_facts.next.name = (core_str_t){NULL, 4};
    lead_test_expect_refused(test);

    lead_test_reset();
    lead_test_facts.next.full_day = lead_test_str("Bad\xFF" "Day");
    lead_test_expect_refused(test);

    lead_test_reset();
    lead_test_facts.cancelled_name = lead_test_str("Bad\xFF" "Cancel");
    lead_test_expect_refused(test);
}

CTEST_SUITE(
    "lead",
    {"running_table_rows", lead_test_t_running_table_rows},
    {"before_table_rows", lead_test_t_before_table_rows},
    {"empty_over_and_next", lead_test_t_empty_over_and_next},
    {"shift_replaces_next_and_calendar_failed", lead_test_t_shift_replaces_next_and_calendar_failed},
    {"left_out_parts_events", lead_test_t_left_out_parts_events},
    {"left_out_parts_shift", lead_test_t_left_out_parts_shift},
    {"left_out_parts_next", lead_test_t_left_out_parts_next},
    {"other_event_and_more", lead_test_t_other_event_and_more},
    {"unknown_states_never_say_none", lead_test_t_unknown_states_never_say_none},
    {"name_lengths_and_cleaning", lead_test_t_name_lengths_and_cleaning},
    {"cyrillic_border", lead_test_t_cyrillic_border},
    {"emoji_border", lead_test_t_emoji_border},
    {"long_names_keep_times_and_stop", lead_test_t_long_names_keep_times_and_stop},
    {"long_line_never_cuts_other_cell", lead_test_t_long_line_never_cuts_other_cell},
    {"when_and_opens_countdown", lead_test_t_when_and_opens_countdown},
    {"opens_edges_and_more", lead_test_t_opens_edges_and_more},
    {"when_earlier_running", lead_test_t_when_earlier_running},
    {"when_next_and_cancelled", lead_test_t_when_next_and_cancelled},
    {"null_and_utf8_refusals", lead_test_t_null_and_utf8_refusals})
