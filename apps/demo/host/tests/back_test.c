#include <stdio.h>
#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_late_so_bytes.h"
#include "apps/demo/file/demo_more_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

enum { ADDED = 3, BYTES_ASIDE = 1048576, PATH_BYTES = 2000 };

static const char PIECE[] = "rawcut01";

static life_answer answer;
static order_kit_file before;
static const char *version = "\"0.1.0\"";

static bool added(uint32_t counter) {
    return life_ask(life_counter("add", counter), &answer) && strstr(answer.text, " is now 1 (changed by 1)") != NULL;
}

static bool all_are_there(void) {
    for (uint32_t counter = 1; counter <= ADDED; counter++) {
        if (!life_ask(life_counter("show", counter), &answer) || strstr(answer.text, " is 1.") == NULL) return false;
    }
    return true;
}

static bool it_answers(void) {
    return life_ask(life_hello, &answer) && strstr(answer.text, version) != NULL;
}

static bool it_serves(void) {
    if (before.bytes == NULL) before = (order_kit_file){.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    return order_kit_give(before) && life_start() && life_serves() && added(1) && added(2);
}

static bool it_goes_on(void) {
    return it_answers() && added(ADDED) && all_are_there();
}

static bool it_serves_again(void) {
    return life_start() && life_serves() && it_answers() && all_are_there();
}

static void check_that_it_goes_on(ctest_t *test, order_kit_file bad, const char *sentence) {
    CHECK(test, it_serves());
    CHECK(test, order_kit_give(bad) && life_said(sentence));
    CHECK(test, it_goes_on());
    CHECK_EQ_I64(test, life_stop(), 0);
    CHECK(test, strstr(life_words(), "stays loaded") == NULL);
    CHECK(test, it_serves_again());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_a_file_of_another_boundary_changes_nothing(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = 2};
    check_that_it_goes_on(test, bad, "it was built for another version of the program");
}

static void t_one_that_cannot_read_the_event_file_changes_nothing(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    before = (order_kit_file){.bytes = demo_more_so_bytes, .size = demo_more_so_bytes_len, .number = 1};
    version = "\"0.2.0\"";
    check_that_it_goes_on(test, bad, "the new application cannot read the event file: ");
}

static void t_one_that_fails_after_the_old_one_closed_gives_way_to_it(ctest_t *test) {
    order_kit_file bad = {.bytes = demo_late_so_bytes, .size = demo_late_so_bytes_len, .number = 2};
    check_that_it_goes_on(test, bad, "back to the application before");
}

static uint32_t pieces_aside(void) {
    static char bytes[BYTES_ASIDE];
    static char path[PATH_BYTES];
    uint32_t pieces = 0;
    size_t length = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/data/events.raw.cut", order_kit_folder);
    file = fopen(path, "rb");
    if (file == NULL) return 0;
    length = fread(bytes, 1, sizeof bytes, file);
    (void)fclose(file);
    for (size_t index = 0; index + sizeof PIECE <= length; index++) pieces += memcmp(bytes + index, PIECE, sizeof PIECE - 1u) == 0 ? 1u : 0u;
    return pieces;
}

static void t_what_two_failed_ones_wrote_stays_aside(ctest_t *test) {
    order_kit_file late = {.bytes = demo_late_so_bytes, .size = demo_late_so_bytes_len, .number = 2};
    uint32_t first;
    check_that_it_goes_on(test, late, "back to the application before");
    first = pieces_aside();
    CHECK(test, first > 0);
    late.number = 3;
    CHECK(test, life_start() && life_serves() && order_kit_give(late));
    CHECK(test, life_said("back to the application before") && it_answers() && all_are_there());
    CHECK_EQ_I64(test, life_stop(), 0);
    CHECK_EQ_U64(test, pieces_aside(), first * 2u);
}

CTEST_SUITE("back",
            {"a_file_of_another_boundary_changes_nothing", t_a_file_of_another_boundary_changes_nothing},
            {"one_that_cannot_read_the_event_file_changes_nothing", t_one_that_cannot_read_the_event_file_changes_nothing},
            {"one_that_fails_after_the_old_one_closed_gives_way_to_it", t_one_that_fails_after_the_old_one_closed_gives_way_to_it},
            {"what_two_failed_ones_wrote_stays_aside", t_what_two_failed_ones_wrote_stays_aside})
