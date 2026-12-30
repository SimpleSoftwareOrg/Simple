#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_late_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/file/demo_small_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

enum { ADDED = 3 };

static life_answer answer;

static bool added(uint32_t counter) {
    return life_ask(life_counter("add", counter), &answer) && strstr(answer.text, " is now 1 (changed by 1)") != NULL;
}

static bool all_are_there(void) {
    for (uint32_t counter = 1; counter <= ADDED; counter++) {
        if (!life_ask(life_counter("show", counter), &answer) || strstr(answer.text, " is 1.") == NULL) return false;
    }
    return true;
}

static bool a_answers(void) {
    return life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static bool a_serves(void) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    return order_kit_give(one) && life_start() && life_serves() && added(1) && added(2);
}

static bool a_goes_on(void) {
    return a_answers() && added(ADDED) && all_are_there();
}

static bool a_serves_again(void) {
    return life_start() && life_serves() && a_answers() && all_are_there();
}

static void check_that_a_goes_on(ctest_t *test, order_kit_file bad, const char *sentence) {
    CHECK(test, a_serves());
    CHECK(test, order_kit_give(bad) && life_said(sentence));
    CHECK(test, a_goes_on());
    CHECK_EQ_I64(test, life_stop(), 0);
    CHECK(test, strstr(life_words(), "stays loaded") == NULL);
    CHECK(test, a_serves_again());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_a_file_of_another_boundary_changes_nothing(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = 2};
    check_that_a_goes_on(test, bad, "it was built for another version of the program");
}

static void t_one_that_cannot_read_the_event_file_changes_nothing(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_small_so_bytes, .size = demo_small_so_bytes_len, .number = 2};
    check_that_a_goes_on(test, bad, "the new application cannot read the event file: ");
}

static void t_one_that_fails_after_the_old_one_closed_gives_way_to_it(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_late_so_bytes, .size = demo_late_so_bytes_len, .number = 2};
    check_that_a_goes_on(test, bad, "back to the application before");
}

CTEST_SUITE("back",
            {"a_file_of_another_boundary_changes_nothing", t_a_file_of_another_boundary_changes_nothing},
            {"one_that_cannot_read_the_event_file_changes_nothing", t_one_that_cannot_read_the_event_file_changes_nothing},
            {"one_that_fails_after_the_old_one_closed_gives_way_to_it", t_one_that_fails_after_the_old_one_closed_gives_way_to_it})
