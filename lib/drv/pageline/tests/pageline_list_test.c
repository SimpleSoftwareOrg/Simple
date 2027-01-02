#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

enum { LIST_TEXT = 1024, LIST_TURNS_MAX = 64, LIST_FULL_ASKS = PAGELINE_LINES * PAGELINE_PAGES_MAX, LIST_LONGEST = LIST_FULL_ASKS / PAGELINE_TURN_ASKS };
enum { LIST_OF_ONE = PAGELINE_PER_PERSON * PAGELINE_PAGES_MAX / PAGELINE_TURN_ASKS };

static const char LIST_HELLO[] = "{\"v\":1,\"hello\":{\"mark\":\"1\"}}";
static const char LIST_ONE[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}],\"ask\":true,\"list\":7}";
static const char LIST_TWO[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},{\"at\":\"/bar\",\"mark\":\"1\"}],\"ask\":true,\"list\":7}";
static const char LIST_PLAIN[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}],\"ask\":true}";

static pageline_kit_client *list_lines[PAGELINE_LINES];
static uint32_t list_count;
static size_t list_heard;
static pageline list_next_driver;

static pageline_kit_client *list_line(ctest_t *test) {
    CHECK(test, pageline_kit_start());
    list_lines[0] = pageline_kit_greet("page01", LIST_HELLO);
    CHECK(test, list_lines[0] != NULL);
    list_heard = list_lines[0]->out_len;
    return list_lines[0];
}

static void list_next(ctest_t *test, const pageline_kit_client *client, const char *wanted) {
    pageline_kit_frame frame = {0};
    CHECK(test, pageline_kit_next_frame(client, &list_heard, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, wanted));
}

static void list_silent(ctest_t *test, const pageline_kit_client *client) {
    pageline_kit_frame frame = {0};
    CHECK(test, !pageline_kit_next_frame(client, &list_heard, &frame));
}

static void t_what_changed_is_named_before_the_list_is_called_checked(ctest_t *test) {
    pageline_kit_client *client = list_line(test);
    pageline_kit_state.mark = 2u;
    pageline_kit_set_page("/nights", 2u, false);
    CHECK(test, pageline_kit_feed_text(client, LIST_TWO));
    pageline_kit_turns(4);
    list_next(test, client, "{\"n\":2,\"changed\":[\"/nights\"],\"mark\":\"2\"}");
    list_next(test, client, "{\"n\":3,\"alive\":true,\"checked\":true,\"list\":7,\"mark\":\"2\"}");
    list_silent(test, client);
}

static void t_a_page_that_is_gone_is_named_before_too(ctest_t *test) {
    pageline_kit_client *client = list_line(test);
    pageline_kit_state.mark = 2u;
    pageline_kit_set_page("/nights", 2u, true);
    pageline_kit_set_page("/bar", 2u, false);
    CHECK(test, pageline_kit_feed_text(client, LIST_TWO));
    pageline_kit_turns(4);
    list_next(test, client, "\"gone\":[\"/nights\"]");
    list_next(test, client, "\"changed\":[\"/bar\"]");
    list_next(test, client, "\"checked\":true,\"list\":7");
    list_silent(test, client);
}

static void t_an_empty_list_is_checked_at_once(ctest_t *test) {
    pageline_kit_client *client = list_line(test);
    CHECK(test, pageline_kit_feed_text(client, "{\"held\":[],\"ask\":true,\"list\":1}"));
    pageline_kit_turns(1);
    list_next(test, client, "{\"n\":2,\"alive\":true,\"checked\":true,\"list\":1,\"mark\":\"1\"}");
}

static void t_a_list_without_a_number_is_answered_as_before(ctest_t *test) {
    pageline_kit_client *client = list_line(test);
    pageline_kit_state.mark = 2u;
    pageline_kit_set_page("/nights", 2u, false);
    CHECK(test, pageline_kit_feed_text(client, LIST_PLAIN));
    pageline_kit_turns(4);
    list_next(test, client, "{\"n\":2,\"alive\":true,\"mark\":\"2\"}");
    list_next(test, client, "{\"n\":3,\"changed\":[\"/nights\"],\"mark\":\"2\"}");
    list_silent(test, client);
}

static void t_a_number_has_to_be_a_number_and_to_come_once(ctest_t *test) {
    static const char *const bad[] = {"{\"held\":[],\"list\":0}", "{\"held\":[],\"list\":4294967296}", "{\"held\":[],\"list\":\"7\"}",
                                      "{\"held\":[],\"list\":1,\"list\":2}", "{\"held\":[],\"list\":null}"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        pageline_kit_client *client = list_line(test);
        CHECK(test, pageline_kit_feed_text(client, bad[index]));
        pageline_kit_turns(2);
        CHECK_EQ_U64(test, pageline_kit_last_close(client), WSFRAME_CLOSE_BAD_DATA);
    }
}

static const char *list_full(uint32_t number) {
    static char text[LIST_TEXT];
    size_t used = (size_t)snprintf(text, sizeof text, "{\"ask\":true,\"list\":%u,\"held\":[", number);
    for (uint32_t page = 0; page < PAGELINE_PAGES_MAX; page++) {
        used += (size_t)snprintf(text + used, sizeof text - used, "%s{\"at\":\"/page%u\",\"mark\":\"1\"}", page == 0 ? "" : ",", page);
    }
    (void)snprintf(text + used, sizeof text - used, "]}");
    return text;
}

static bool list_all_lines(uint32_t number) {
    for (uint32_t index = 0; index < list_count; index++) {
        if (!pageline_kit_feed_text(list_lines[index], list_full(number))) return false;
    }
    return true;
}

static bool list_house(uint32_t lines) {
    if (!pageline_kit_start()) return false;
    list_count = lines;
    for (uint32_t index = 0; index < list_count; index++) {
        if (lines > PAGELINE_PER_PERSON) pageline_kit_state.forced_person = index + 1u;
        list_lines[index] = pageline_kit_greet("page01", LIST_HELLO);
        if (list_lines[index] == NULL) return false;
    }
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_turns(1);
    return true;
}

static uint32_t list_told(const char *wanted) {
    uint32_t told = 0;
    for (uint32_t index = 0; index < list_count; index++) told += pageline_kit_output_contains(list_lines[index], wanted) ? 1u : 0u;
    return told;
}

static uint32_t list_turns(const char *wanted, bool restless) {
    for (uint32_t turn = 1; turn <= LIST_TURNS_MAX; turn++) {
        if (restless) pageline_kit_state.mark++;
        pageline_kit_turn(0);
        if (restless) pageline_kit_wait(PAGELINE_POLL_MS);
        if (list_told(wanted) == list_count) return turn;
    }
    return 0;
}

static void t_the_longest_comparison_is_twenty_four_turns(ctest_t *test) {
    CHECK(test, list_house(PAGELINE_LINES));
    CHECK(test, list_all_lines(3));
    pageline_kit_state.state_calls = 0;
    const uint32_t turns = list_turns("\"checked\":true,\"list\":3", false);
    fprintf(stderr, "longest comparison: %u turns, %u pages asked\n", turns, pageline_kit_state.state_calls);
    CHECK_EQ_U64(test, pageline_kit_state.state_calls, LIST_FULL_ASKS);
    CHECK(test, turns > 0 && turns <= LIST_LONGEST + 1u);
}

static void t_changes_without_end_do_not_hold_the_answer_back(ctest_t *test) {
    CHECK(test, list_house(PAGELINE_PER_PERSON));
    CHECK(test, list_all_lines(3));
    const uint32_t turns = list_turns("\"checked\":true,\"list\":3", true);
    CHECK(test, turns > 0 && turns <= LIST_OF_ONE + 1u);
}

static void t_a_newer_list_takes_the_answer_of_the_one_before(ctest_t *test) {
    CHECK(test, list_house(PAGELINE_PER_PERSON));
    CHECK(test, list_all_lines(3));
    pageline_kit_turns(2);
    const uint32_t early = list_told("\"list\":3");
    CHECK_EQ_U64(test, early, 0);
    pageline_kit_state.mark++;
    pageline_kit_set_page("/page11", pageline_kit_state.mark, false);
    CHECK(test, list_all_lines(4));
    const uint32_t turns = list_turns("\"checked\":true,\"list\":4", false);
    CHECK(test, turns > 1u);
    CHECK_EQ_U64(test, list_told("\"list\":3"), 0);
    CHECK_EQ_U64(test, list_told("\"changed\":[\"/page11\"]"), list_count);
    for (uint32_t index = 0; index < list_count; index++) {
        list_heard = pageline_kit_ws_offset(list_lines[index]);
        list_next(test, list_lines[index], "hello");
        list_next(test, list_lines[index], "\"changed\":[\"/page11\"]");
        list_next(test, list_lines[index], "\"checked\":true,\"list\":4");
    }
}

static void t_a_shorter_list_owes_nothing_of_the_longer_one(ctest_t *test) {
    pageline_kit_client *client = list_line(test);
    CHECK(test, pageline_kit_feed_text(client, list_full(6)));
    CHECK(test, pageline_kit_feed_text(client, LIST_ONE));
    pageline_kit_turns(LIST_OF_ONE);
    list_next(test, client, "\"checked\":true,\"list\":7");
    list_silent(test, client);
}

static void t_a_plain_ask_in_between_proves_the_line_and_no_list(ctest_t *test) {
    CHECK(test, list_house(PAGELINE_PER_PERSON));
    CHECK(test, list_all_lines(3));
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_feed_text(list_lines[3], "{\"ask\":true}"));
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_output_contains(list_lines[3], "{\"n\":2,\"alive\":true,\"mark\":\"1\"}"));
    CHECK(test, list_turns("\"checked\":true,\"list\":3", false) > 0);
}

static void t_an_exchange_in_the_middle_finishes_the_comparison_in_the_next(ctest_t *test) {
    pageline_config config;
    pageline_kit_client *client = list_line(test);
    drv_turn turn = {.starts = evhost_starts(&pageline_kit_host)};
    CHECK(test, pageline_kit_feed_text(client, LIST_ONE));
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_driver.slots[0].record.owed_checked && pageline_kit_driver.slots[0].record.list_bits == 1u);
    list_silent(test, client);
    config = pageline_kit_driver.config;
    CHECK(test, pageline_init(&list_next_driver, &config));
    list_next_driver.slots[0] = pageline_kit_driver.slots[0];
    pageline_kit_state.mark = 9u;
    pageline_kit_set_page("/nights", 9u, false);
    pageline_take_over(&list_next_driver, pageline_still_open(&pageline_kit_driver));
    for (uint32_t round = 0; round < 3u; round++) pageline_turn(&list_next_driver, &turn);
    list_next(test, client, "\"changed\":[\"/nights\"],\"mark\":\"9\"");
    list_next(test, client, "\"checked\":true,\"list\":7");
}

CTEST_SUITE("pageline_list",
            {"what_changed_is_named_before_the_list_is_called_checked", t_what_changed_is_named_before_the_list_is_called_checked},
            {"a_page_that_is_gone_is_named_before_too", t_a_page_that_is_gone_is_named_before_too},
            {"an_empty_list_is_checked_at_once", t_an_empty_list_is_checked_at_once},
            {"a_list_without_a_number_is_answered_as_before", t_a_list_without_a_number_is_answered_as_before},
            {"a_number_has_to_be_a_number_and_to_come_once", t_a_number_has_to_be_a_number_and_to_come_once},
            {"the_longest_comparison_is_twenty_four_turns", t_the_longest_comparison_is_twenty_four_turns},
            {"changes_without_end_do_not_hold_the_answer_back", t_changes_without_end_do_not_hold_the_answer_back},
            {"a_newer_list_takes_the_answer_of_the_one_before", t_a_newer_list_takes_the_answer_of_the_one_before},
            {"a_shorter_list_owes_nothing_of_the_longer_one", t_a_shorter_list_owes_nothing_of_the_longer_one},
            {"a_plain_ask_in_between_proves_the_line_and_no_list", t_a_plain_ask_in_between_proves_the_line_and_no_list},
            {"an_exchange_in_the_middle_finishes_the_comparison_in_the_next", t_an_exchange_in_the_middle_finishes_the_comparison_in_the_next})
