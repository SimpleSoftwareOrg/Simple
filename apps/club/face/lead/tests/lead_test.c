#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "ctest/ctest.h"

static lead_facts lead_test_facts;
static lead_words lead_test_words;
static char lead_test_long_a[5001];
static char lead_test_long_b[5001];

static core_str_t lead_test_str(const char *text) {
    return core_str_from_cstr(text);
}

static void lead_test_reset(void) {
    memset(&lead_test_facts, 0, sizeof lead_test_facts);
    memset(&lead_test_words, 0x5A, sizeof lead_test_words);
    lead_test_facts.events_known = true;
    lead_test_facts.shift.event = LEAD_NO_EVENT;
}

static void lead_test_set_event(uint32_t slot, const char *name, const char *from, const char *until) {
    lead_test_facts.events[slot].name = lead_test_str(name);
    lead_test_facts.events[slot].from = lead_test_str(from);
    lead_test_facts.events[slot].until = lead_test_str(until);
}

static void lead_test_set_shift(uint8_t state, const char *place, const char *from, const char *until) {
    lead_test_facts.shift.state = state;
    lead_test_facts.shift.place = lead_test_str(place);
    lead_test_facts.shift.from = lead_test_str(from);
    lead_test_facts.shift.until = lead_test_str(until);
}

static void lead_test_expect_refused(ctest_t *test, lead_result want) {
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), want);
    CHECK_EQ_U64(test, lead_test_words.result, want);
    CHECK_EQ_U64(test, lead_test_words.event, LEAD_NO_EVENT);
    CHECK_EQ_STR(test, lead_test_words.name, "");
    CHECK_EQ_STR(test, lead_test_words.first, "");
    CHECK_EQ_STR(test, lead_test_words.second, "");
}

static void lead_test_t_running_table_rows(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_facts.events[0].is_running = true;
    lead_test_facts.shift.event = 0;

    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "22:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.name, "Lantern Night");
    CHECK_EQ_STR(test, lead_test_words.first, "Open until 05:00.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "01:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_OVER, "Bar 2", "22:00", "01:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "Your shift is over.");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You do not work tonight.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "");
}

static void lead_test_t_before_table_rows(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_facts.shift.event = 0;

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "01:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.name, "Lantern Night");
    CHECK_EQ_STR(test, lead_test_words.first, "Tonight, 22:00 to 05:00.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Tonight, 22:00 to 05:00.");
    CHECK_EQ_STR(test, lead_test_words.second, "You do not work tonight.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "");
}

static void lead_test_t_empty_over_and_next(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, lead_test_words.event, LEAD_NO_EVENT);
    CHECK_EQ_STR(test, lead_test_words.name, "");
    CHECK_EQ_STR(test, lead_test_words.first, "No event tonight.");
    CHECK_EQ_STR(test, lead_test_words.second, "Next: Paper Boats, Fri 22 January.");

    lead_test_facts.next.name = lead_test_str("");
    lead_test_facts.next.day_words = lead_test_str("");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "");

    lead_test_facts.count = 1;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_facts.events[0].is_over = true;
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "The event of tonight is over.");

    lead_test_facts.count = 2;
    lead_test_set_event(1, "Paper Boats", "23:00", "06:00");
    lead_test_facts.events[1].is_over = true;
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "The events of tonight are over.");
}

static void lead_test_t_shift_replaces_next_and_calendar_failed(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "No event tonight.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, 22:00 to 02:00.");

    lead_test_facts.events_known = false;
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "22:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.name, "");
    CHECK_EQ_STR(test, lead_test_words.first, "The events of tonight could not be read just now.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_UNKNOWN, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "The events of tonight could not be read just now.");
    CHECK_EQ_STR(test, lead_test_words.second, "");

    lead_test_set_shift(LEAD_SHIFT_NONE, "", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "");
}

static void lead_test_t_left_out_parts_events(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "Lantern Night", "22:00", "");
    lead_test_facts.events[0].is_running = true;
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Open now.");

    lead_test_facts.events[0].is_running = false;
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Tonight from 22:00.");

    lead_test_set_event(0, "Lantern Night", "", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Tonight until 05:00.");

    lead_test_set_event(0, "Lantern Night", "\n\xE2\x80\xAE", " \t ");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Tonight.");
}

static void lead_test_t_left_out_parts_shift(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_facts.events[0].is_running = true;

    lead_test_set_shift(LEAD_SHIFT_RUNNING, "", "", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You work until 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "", "01:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You work 01:00 to 05:00.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "", "");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2.");

    lead_test_set_shift(LEAD_SHIFT_BEFORE, "\n", "\xE2\x80\xAE", " ");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "You work tonight.");
}

static void lead_test_t_left_out_parts_next(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.next.name = lead_test_str("Paper Boats");
    lead_test_facts.next.day_words = lead_test_str("");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "Next: Paper Boats.");

    lead_test_facts.next.name = lead_test_str("\xE2\x80\xAE");
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.second, "Next: Fri 22 January.");
}

static void lead_test_t_selection_other_event_and_more(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 2;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_set_event(1, "Paper Boats", "23:00", "06:00");
    lead_test_facts.events[0].is_running = true;
    lead_test_facts.events[1].is_running = true;
    lead_test_facts.shift.event = 1;
    lead_test_set_shift(LEAD_SHIFT_RUNNING, "Bar 2", "23:00", "06:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, lead_test_words.event, 1);
    CHECK_EQ_STR(test, lead_test_words.name, "Paper Boats");
    CHECK_EQ_STR(test, lead_test_words.first, "Open until 06:00. One more event tonight.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, until 06:00.");

    lead_test_facts.events[1].is_running = false;
    lead_test_facts.events_left = 2;
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, lead_test_words.event, 0);
    CHECK_EQ_STR(test, lead_test_words.first, "Open until 05:00. 3 more events tonight.");
    CHECK_EQ_STR(test, lead_test_words.second, "You: Bar 2, 22:00 to 02:00, at Paper Boats.");

    lead_test_facts.events[1].is_over = true;
    lead_test_facts.events_left = 0;
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.first, "Open until 05:00.");
}

static void lead_test_check_no_do_not_work(ctest_t *test, uint8_t state) {
    lead_test_set_shift(state, "Bar 2", "01:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK(test, strstr(lead_test_words.second, "do not work") == NULL);
}

static void lead_test_t_unknown_states_never_say_none(ctest_t *test) {
    for (uint32_t value = 0; value <= 255u; value++) {
        uint8_t state = (uint8_t)value;
        if (state != 0 && state < 5u) continue;
        lead_test_reset();
        lead_test_facts.count = 1;
        lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
        lead_test_facts.events[0].is_running = true;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.events[0].is_running = false;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.events[0].is_over = true;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.count = 0;
        lead_test_check_no_do_not_work(test, state);
        lead_test_facts.events_known = false;
        lead_test_check_no_do_not_work(test, state);
    }
}

static void lead_test_t_name_lengths_and_cleaning(ctest_t *test) {
    memset(lead_test_long_a, 'a', 5000);
    lead_test_long_a[5000] = '\0';
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "", "22:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.name, "");

    lead_test_facts.events[0].name = (core_str_t){lead_test_long_a, 199};
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 199);
    CHECK(test, strstr(lead_test_words.name, "\xE2\x80\xA6") == NULL);

    lead_test_facts.events[0].name = (core_str_t){lead_test_long_a, 200};
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 199);
    CHECK_EQ_STR(test, lead_test_words.name + 196, "\xE2\x80\xA6");

    lead_test_facts.events[0].name = (core_str_t){lead_test_long_a, 5000};
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 199);
    CHECK_EQ_STR(test, lead_test_words.name + 196, "\xE2\x80\xA6");

    lead_test_set_event(0, " \nLantern\r\n\t\xE2\x80\xAE" "Night\x7F ", "22:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_STR(test, lead_test_words.name, "Lantern Night");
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
    lead_test_facts.count = 1;
    lead_test_set_event(0, lead_test_long_b, "22:00", "05:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 199);
    CHECK_EQ_STR(test, lead_test_words.name + 196, "\xE2\x80\xA6");
}

static void lead_test_t_emoji_border(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "", "22:00", "05:00");
    memset(lead_test_long_a, 'x', 194);
    memcpy(lead_test_long_a + 194,
           "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6", 25);
    lead_test_long_a[219] = '\0';
    lead_test_facts.events[0].name = (core_str_t){lead_test_long_a, 219};
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 197);
    CHECK_EQ_STR(test, lead_test_words.name + 194, "\xE2\x80\xA6");

    memset(lead_test_long_a, 'z', 192);
    memcpy(lead_test_long_a + 192, "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD", 8);
    lead_test_long_a[200] = '\0';
    lead_test_facts.events[0].name = (core_str_t){lead_test_long_a, 200};
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK_EQ_U64(test, strlen(lead_test_words.name), 195);
    CHECK_EQ_STR(test, lead_test_words.name + 192, "\xE2\x80\xA6");
}

static void lead_test_t_long_names_keep_times_and_stop(ctest_t *test) {
    memset(lead_test_long_a, 'q', 5000);
    lead_test_long_a[5000] = '\0';
    lead_test_reset();
    lead_test_facts.count = 2;
    lead_test_set_event(0, "Lantern Night", "22:00", "05:00");
    lead_test_set_event(1, lead_test_long_a, "23:00", "06:00");
    lead_test_facts.events[0].is_running = true;
    lead_test_facts.shift.event = 1;
    lead_test_set_shift(LEAD_SHIFT_BEFORE, "Bar 2", "22:00", "02:00");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK(test, core_str_starts_with(lead_test_str(lead_test_words.second), lead_test_str("You: Bar 2, 22:00 to 02:00, at ")));
    CHECK_EQ_STR(test, lead_test_words.second + strlen(lead_test_words.second) - 4, "\xE2\x80\xA6.");

    lead_test_reset();
    lead_test_facts.next.name = (core_str_t){lead_test_long_a, 5000};
    lead_test_facts.next.day_words = lead_test_str("Fri 22 January");
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, &lead_test_words), LEAD_DONE);
    CHECK(test, core_str_starts_with(lead_test_str(lead_test_words.second), lead_test_str("Next: ")));
    CHECK_EQ_STR(test, lead_test_words.second + strlen(lead_test_words.second) - 20, "\xE2\x80\xA6, Fri 22 January.");
}

static void lead_test_t_null_refusals(ctest_t *test) {
    CHECK_EQ_U64(test, lead_write(NULL, NULL), LEAD_ERR_NULL);
    lead_test_reset();
    CHECK_EQ_U64(test, lead_write(&lead_test_facts, NULL), LEAD_ERR_NULL);
    CHECK_EQ_U64(test, lead_write(NULL, &lead_test_words), LEAD_ERR_NULL);
    CHECK_EQ_U64(test, lead_test_words.result, LEAD_ERR_NULL);
    CHECK_EQ_U64(test, lead_test_words.event, LEAD_NO_EVENT);
    CHECK_EQ_STR(test, lead_test_words.name, "");
    CHECK_EQ_STR(test, lead_test_words.first, "");
    CHECK_EQ_STR(test, lead_test_words.second, "");
}

static void lead_test_t_input_refusals(ctest_t *test) {
    lead_test_reset();
    lead_test_facts.count = 9;
    lead_test_expect_refused(test, LEAD_ERR_EVENTS);

    lead_test_reset();
    lead_test_facts.count = 0;
    lead_test_facts.shift.event = 0;
    lead_test_expect_refused(test, LEAD_ERR_SHIFT_EVENT);

    lead_test_reset();
    lead_test_facts.count = 2;
    lead_test_facts.shift.event = 2;
    lead_test_expect_refused(test, LEAD_ERR_SHIFT_EVENT);

    lead_test_reset();
    lead_test_facts.count = 1;
    lead_test_set_event(0, "Bad\xFFName", "22:00", "05:00");
    lead_test_expect_refused(test, LEAD_ERR_UTF8);

    lead_test_reset();
    lead_test_facts.next.name = (core_str_t){NULL, 4};
    lead_test_expect_refused(test, LEAD_ERR_UTF8);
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
    {"selection_other_event_and_more", lead_test_t_selection_other_event_and_more},
    {"unknown_states_never_say_none", lead_test_t_unknown_states_never_say_none},
    {"name_lengths_and_cleaning", lead_test_t_name_lengths_and_cleaning},
    {"cyrillic_border", lead_test_t_cyrillic_border},
    {"emoji_border", lead_test_t_emoji_border},
    {"long_names_keep_times_and_stop", lead_test_t_long_names_keep_times_and_stop},
    {"null_refusals", lead_test_t_null_refusals},
    {"input_refusals", lead_test_t_input_refusals})
