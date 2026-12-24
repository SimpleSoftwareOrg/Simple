#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/designpath/tests/designpath_kit.h"

enum { RULE_ONE = 1, RULE_TWO, RULE_THREE, MANY_RULES = 70, FAN = 40 };

static const designpath_event g_let_in[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_LET_IN}, {.role = DESIGNPATH_THEN, .event = EVENT_COUNTED}};
static const designpath_event g_scan[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN}, {.role = DESIGNPATH_THEN, .event = EVENT_OPEN}};
static const designpath_event g_unknown[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN}, {.role = DESIGNPATH_THEN, .event = 99}};

static designpath_kit g_kit;
static designpath_room g_room;
static designpath_gaps g_gaps;

static bool find(const designpath_example *examples, uint32_t example_count, const uint32_t *rules, uint32_t rule_count) {
    designpath_set set = {.examples = examples, .rules = rules, .example_count = example_count, .rule_count = rule_count};
    return designpath_find_gaps(&g_kit.design, &set, &g_room, &g_gaps);
}

static void t_a_module_that_no_example_passes_is_listed(ctest_t *test) {
    static const uint32_t rules[] = {RULE_ONE};
    static const designpath_example examples[] = {{RULE_ONE, g_let_in, 2}, {RULE_ONE, g_scan, 2}};
    designpath_kit_door(&g_kit);
    CHECK(test, find(examples, 1, rules, 1));
    CHECK_EQ_U64(test, g_gaps.modules.count, 3);
    CHECK_EQ_U64(test, g_gaps.modules.named[0], designpath_kit_name(DOOR_LOCK));
    CHECK_EQ_U64(test, g_gaps.modules.named[1], designpath_kit_name(DOOR_BOOK));
    CHECK_EQ_U64(test, g_gaps.modules.named[2], designpath_kit_name(DOOR_ENTRY));
    CHECK(test, find(examples, 2, rules, 1));
    CHECK(test, g_gaps.modules.count == 0 && g_gaps.left_out == 0 && g_gaps.rules.count == 0);
    CHECK(test, find(NULL, 0, NULL, 0));
    CHECK_EQ_U64(test, g_gaps.modules.count, 4);
}

static void t_a_module_that_only_sends_is_passed_when_its_event_starts(ctest_t *test) {
    static const uint32_t rules[] = {RULE_ONE};
    static const designpath_example examples[] = {{RULE_ONE, g_scan, 2}};
    designpath_kit_door(&g_kit);
    designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_PARTS, .event = EVENT_OTHER, .partner = DOOR_CLUB, .way = DESIGNFIT_OUT});
    CHECK(test, find(examples, 1, rules, 1));
    CHECK(test, g_gaps.modules.count == 1 && g_gaps.modules.named[0] == designpath_kit_name(DOOR_PARTS));
    designpath_kit_link(&g_kit, DOOR_PARTS, EVENT_SCAN, DOOR_CLUB);
    CHECK(test, find(examples, 1, rules, 1));
    CHECK_EQ_U64(test, g_gaps.modules.count, 0);
}

static void t_a_rule_without_an_example_is_listed(ctest_t *test) {
    static const uint32_t rules[] = {RULE_THREE, RULE_TWO, RULE_ONE};
    static const designpath_example examples[] = {{RULE_TWO, g_scan, 2}};
    designpath_kit_door(&g_kit);
    CHECK(test, find(examples, 1, rules, 3));
    CHECK_EQ_U64(test, g_gaps.rules.count, 2);
    CHECK(test, g_gaps.rules.named[0] == RULE_ONE && g_gaps.rules.named[1] == RULE_THREE);
}

static void t_an_example_that_was_not_followed_passes_no_module(ctest_t *test) {
    static const uint32_t rules[] = {RULE_ONE};
    static const designpath_example examples[] = {{RULE_ONE, g_unknown, 2}, {RULE_ONE, g_scan, 2}};
    designpath_kit_door(&g_kit);
    CHECK(test, find(examples, 1, rules, 1));
    CHECK(test, g_gaps.left_out == 1 && g_gaps.modules.count == 4 && g_gaps.rules.count == 0);
    for (uint32_t part = 0; part < FAN; part++) {
        designpath_kit_part_below(&g_kit, DOOR_DOOR);
        designpath_kit_link(&g_kit, DOOR_LOCK, EVENT_OTHER, DOOR_PARTS + part);
        designpath_kit_link(&g_kit, DOOR_ENTRY, EVENT_FIRST_FREE + part, DOOR_LOCK);
        designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_SCAN, EVENT_FIRST_FREE + part);
        designpath_kit_give(&g_kit, DOOR_LOCK, EVENT_FIRST_FREE + part, EVENT_OTHER);
    }
    CHECK(test, find(&examples[1], 1, rules, 1));
    CHECK(test, g_gaps.left_out == 1 && g_gaps.modules.count == 4 + FAN);
}

static void t_more_than_64_rules_are_counted_and_the_smallest_named(ctest_t *test) {
    uint32_t rules[MANY_RULES] = {0};
    for (uint32_t place = 0; place < MANY_RULES; place++) rules[place] = MANY_RULES - place;
    designpath_kit_door(&g_kit);
    CHECK(test, find(NULL, 0, rules, MANY_RULES));
    CHECK_EQ_U64(test, g_gaps.rules.count, MANY_RULES);
    for (uint32_t place = 0; place < DESIGNPATH_NAMED; place++) CHECK_EQ_U64(test, g_gaps.rules.named[place], place + 1u);
}

static void t_a_set_that_names_nothing_is_refused(ctest_t *test) {
    static const uint32_t rules[] = {RULE_ONE, RULE_ONE};
    static const designpath_example examples[] = {{RULE_ONE, g_scan, 2}, {RULE_TWO, g_scan, 2}, {RULE_ONE, g_scan, 1}};
    designpath_kit_door(&g_kit);
    CHECK(test, find(examples, 1, rules, 1));
    CHECK(test, !find(examples, 1, rules, 2));
    CHECK(test, !find(examples, 2, rules, 1));
    CHECK(test, !find(&examples[2], 1, rules, 1));
    g_kit.lines[0].part = DOOR_PARTS;
    CHECK(test, !find(examples, 1, rules, 1));
}

static void t_a_set_above_a_limit_or_without_rows_is_refused(ctest_t *test) {
    static const uint32_t rules[] = {RULE_ONE};
    static const designpath_example examples[] = {{RULE_ONE, g_scan, 2}};
    designpath_kit_door(&g_kit);
    CHECK(test, find(examples, 1, rules, 1));
    CHECK(test, !find(NULL, 1, rules, 1));
    CHECK(test, !find(examples, 1, NULL, 1));
    CHECK(test, !designpath_find_gaps(&g_kit.design, NULL, &g_room, &g_gaps));
    CHECK(test, !find(NULL, 0, rules, DESIGNPATH_RULES + 1));
    CHECK(test, !find(examples, DESIGNPATH_EXAMPLES + 1, rules, 1));
}

CTEST_SUITE("designpath_gaps", {"a_module_that_no_example_passes_is_listed", t_a_module_that_no_example_passes_is_listed},
            {"a_module_that_only_sends_is_passed_when_its_event_starts", t_a_module_that_only_sends_is_passed_when_its_event_starts},
            {"a_rule_without_an_example_is_listed", t_a_rule_without_an_example_is_listed},
            {"an_example_that_was_not_followed_passes_no_module", t_an_example_that_was_not_followed_passes_no_module},
            {"more_than_64_rules_are_counted_and_the_smallest_named", t_more_than_64_rules_are_counted_and_the_smallest_named},
            {"a_set_that_names_nothing_is_refused", t_a_set_that_names_nothing_is_refused},
            {"a_set_above_a_limit_or_without_rows_is_refused", t_a_set_above_a_limit_or_without_rows_is_refused})
