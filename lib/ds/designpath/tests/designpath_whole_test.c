#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/designpath/tests/designpath_kit.h"

enum {
    ORDERS = 100,
    FAN_GIVES = 33,
    FAN_TAKERS = 30,
    FAN_FIRST = 100,
    FAN_LAST = 50,
    DENSE = 32,
    DENSE_TAKERS = 8,
    LINE_FIRST = 100,
    EXAMPLES = 32,
    LONG = 70
};

static designpath_kit g_kit;
static designpath_answer g_first;

static void same_in_every_order(ctest_t *test, const designpath_event *events, uint32_t count) {
    simrng_t random;
    simrng_seed(&random, 1298);
    g_first = *designpath_kit_follow(&g_kit, events, count);
    for (uint32_t order = 0; order < ORDERS; order++) {
        designpath_kit_shuffle(&g_kit, &random);
        CHECK_EQ_MEM(test, designpath_kit_follow(&g_kit, events, count), sizeof g_first, &g_first, sizeof g_first);
    }
}

static void t_the_order_of_the_modules_changes_no_answer(ctest_t *test) {
    static const designpath_event events[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_OPEN},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_COUNTED},
                                              {.role = DESIGNPATH_NEVER, .event = EVENT_OTHER}};
    designpath_kit_door(&g_kit);
    designpath_kit_link(&g_kit, DOOR_ENTRY, EVENT_OTHER, DOOR_LOCK);
    same_in_every_order(test, events, 4);
    CHECK_EQ_U64(test, g_first.verdict, DESIGNPATH_POSSIBLE);
    designpath_kit_door(&g_kit);
    designpath_kit_link(&g_kit, DOOR_ENTRY, EVENT_OTHER, DOOR_LOCK);
    designpath_kit_link(&g_kit, DOOR_ENTRY, EVENT_OTHER, DOOR_BOOK);
    designpath_kit_link(&g_kit, DOOR_ENTRY, EVENT_ASKED, DOOR_LOCK);
    designpath_kit_link(&g_kit, DOOR_LOCK, EVENT_ANSWERED, DOOR_ENTRY);
    designpath_kit_give(&g_kit, DOOR_LOCK, EVENT_ASKED, EVENT_ANSWERED);
    designpath_kit_give(&g_kit, DOOR_LOCK, EVENT_OTHER, EVENT_ASKED);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_OTHER);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_ASKED);
    designpath_kit_give(&g_kit, DOOR_BOOK, EVENT_OTHER, EVENT_OTHER);
    designpath_kit_give(&g_kit, DOOR_BOOK, EVENT_ASKED, EVENT_ASKED);
    same_in_every_order(test, events, 4);
    CHECK_EQ_U64(test, g_first.lost.count, 3);
    CHECK_EQ_U64(test, g_first.forbidden.count, 2);
    CHECK(test, g_first.has_ring && g_first.expected[0].way.count == 4);
}

static void fan(void) {
    designpath_kit_clear(&g_kit);
    for (uint32_t part = 0; part < FAN_TAKERS + 2; part++) designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    designpath_kit_line(&g_kit, (designfit_line){.part = 0, .event = 1, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_IN});
    for (uint32_t event = FAN_FIRST; event < FAN_FIRST + FAN_GIVES; event++) {
        designpath_kit_link(&g_kit, 0, event, 1);
        designpath_kit_give(&g_kit, 0, 1, event);
        designpath_kit_give(&g_kit, 1, event, FAN_LAST);
    }
    for (uint32_t taker = 0; taker < FAN_TAKERS; taker++) designpath_kit_link(&g_kit, 1, FAN_LAST, taker + 2u);
}

static void t_1024_steps_are_followed_and_one_more_is_not(ctest_t *test) {
    fan();
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, FAN_LAST);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, answer->steps, DESIGNPATH_STEPS);
    designpath_kit_line(&g_kit, (designfit_line){.part = 0, .event = 2, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    designpath_kit_give(&g_kit, 0, 1, 2);
    answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, FAN_LAST);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_UNFINISHED);
    CHECK_EQ_U64(test, answer->steps, DESIGNPATH_STEPS);
    CHECK(test, answer->expected_count == 0 && answer->missing == 0 && answer->last == DESIGNFIT_NONE);
}

static void t_the_same_line_twice_is_one_step(ctest_t *test) {
    fan();
    designpath_kit_link(&g_kit, 1, FAN_LAST, 2);
    designpath_kit_give(&g_kit, 1, FAN_FIRST, FAN_LAST);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, FAN_LAST);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, answer->steps, DESIGNPATH_STEPS);
}

static void dense_module(uint32_t part) {
    for (uint32_t taker = 1; taker <= DENSE_TAKERS; taker++) {
        designpath_kit_link(&g_kit, part, part, (part + taker) % DENSE);
        designpath_kit_give(&g_kit, part, (part + DENSE - taker) % DENSE, part);
    }
}

static void largest_design(void) {
    designpath_kit_clear(&g_kit);
    for (uint32_t part = 0; part < DESIGNFIT_PARTS; part++) designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    for (uint32_t part = 0; part < DENSE; part++) dense_module(part);
    for (uint32_t part = DENSE; part + 1u < DESIGNFIT_PARTS; part++) {
        designpath_kit_link(&g_kit, part, LINE_FIRST + part, part + 1u);
        if (part > DENSE) designpath_kit_give(&g_kit, part, LINE_FIRST + part - 1u, LINE_FIRST + part);
    }
}

static void t_64_modules_and_32_examples_end_or_say_that_they_did_not(ctest_t *test) {
    uint32_t last = LINE_FIRST + DESIGNFIT_PARTS - 2u;
    largest_design();
    for (uint32_t example = 0; example < EXAMPLES; example++) {
        bool dense = example < EXAMPLES / 2;
        uint32_t now = dense ? example : LINE_FIRST + DENSE + example - EXAMPLES / 2;
        const designpath_answer *answer = designpath_kit_ask(&g_kit, now, DESIGNPATH_THEN, dense ? DENSE - 1 : last);
        CHECK(test, answer->steps <= DESIGNPATH_STEPS);
        CHECK_EQ_U64(test, answer->verdict, dense ? DESIGNPATH_UNFINISHED : DESIGNPATH_POSSIBLE);
        CHECK_EQ_U64(test, answer->expected[0].way.count, dense ? 0 : last - now);
    }
}

static void t_a_way_longer_than_64_names_its_first_64(ctest_t *test) {
    designpath_kit_clear(&g_kit);
    designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    for (uint32_t event = 0; event <= LONG; event++) {
        designpath_kit_link(&g_kit, event % 2u, event, (event + 1u) % 2u);
        if (event > 0) designpath_kit_give(&g_kit, event % 2u, event - 1u, event);
    }
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 0, DESIGNPATH_THEN, LONG);
    CHECK_EQ_U64(test, answer->expected[0].way.count, LONG);
    CHECK_EQ_U64(test, answer->expected[0].way.named[0].event, 0);
    CHECK_EQ_U64(test, answer->expected[0].way.named[DESIGNPATH_NAMED - 1].event, DESIGNPATH_NAMED - 1);
}

static void t_more_than_64_lost_events_are_counted(ctest_t *test) {
    designpath_kit_door(&g_kit);
    for (uint32_t event = FAN_FIRST; event < FAN_FIRST + LONG; event++) designpath_kit_give(&g_kit, DOOR_LIST, EVENT_LET_IN, event);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_LET_IN, DESIGNPATH_THEN, EVENT_COUNTED);
    CHECK_EQ_U64(test, answer->lost.count, LONG);
    CHECK_EQ_U64(test, answer->lost.named[DESIGNPATH_NAMED - 1].event, FAN_FIRST + DESIGNPATH_NAMED - 1);
}

static void t_more_than_64_unknown_fields_are_counted(ctest_t *test) {
    static uint32_t fields[DESIGNPATH_EVENT_FIELDS];
    static designpath_event events[DESIGNPATH_EVENTS] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN}};
    for (uint32_t place = 0; place < DESIGNPATH_EVENT_FIELDS; place++) fields[place] = place;
    for (uint32_t place = 1; place < DESIGNPATH_EVENTS; place++) {
        events[place] = (designpath_event){DESIGNPATH_THEN, EVENT_OPEN, fields, DESIGNPATH_EVENT_FIELDS};
    }
    designpath_kit_door(&g_kit);
    designpath_kit_field(&g_kit, EVENT_OPEN, 0);
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, DESIGNPATH_EVENTS);
    CHECK_EQ_U64(test, answer->unknown.count, 15 * 31);
    CHECK_EQ_U64(test, answer->unknown.named[DESIGNPATH_NAMED - 1].field, 2);
}

static void t_an_own_ancestor_ends(ctest_t *test) {
    designpath_kit_clear(&g_kit);
    designpath_kit_part_below(&g_kit, 1);
    designpath_kit_part_below(&g_kit, 0);
    designpath_kit_part_below(&g_kit, 0);
    designpath_kit_part_below(&g_kit, 0);
    designpath_kit_link(&g_kit, 2, 1, 3);
    designpath_kit_give(&g_kit, 3, 1, 2);
    designpath_kit_line(&g_kit, (designfit_line){.part = 3, .event = 2, .partner = 0, .way = DESIGNFIT_OUT});
    designpath_kit_line(&g_kit, (designfit_line){.part = 0, .event = 2, .partner = 1, .way = DESIGNFIT_OUT});
    designpath_kit_line(&g_kit, (designfit_line){.part = 1, .event = 2, .partner = 0, .way = DESIGNFIT_OUT});
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 2);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK(test, designpath_kit_is_at(&answer->lost, 0, (designpath_place){designpath_kit_name(3), 2, DESIGNFIT_NONE}));
}

static bool answers(void) {
    return designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN)->verdict != DESIGNPATH_NO_VERDICT;
}

static void t_a_design_that_names_nothing_is_refused(ctest_t *test) {
    designpath_kit_door(&g_kit);
    g_kit.parts[DOOR_LIST].name = g_kit.parts[DOOR_BOOK].name;
    CHECK(test, !answers());
    g_kit.parts[DOOR_LIST].name = DESIGNFIT_NONE;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.parts[DOOR_LIST].parent = DOOR_PARTS;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.lines[0].part = DOOR_PARTS;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.lines[0].partner = DOOR_PARTS;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.lines[0].way = (designfit_way)(DESIGNFIT_RECORDED + 1);
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.gives[0].part = DOOR_PARTS;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    CHECK(test, answers());
}

static void t_a_design_above_a_limit_is_refused(ctest_t *test) {
    designpath_kit_door(&g_kit);
    while (g_kit.tree.part_count < DESIGNFIT_PARTS) designpath_kit_part_below(&g_kit, DOOR_CLUB);
    while (g_kit.tree.line_count < DESIGNFIT_LINES) designpath_kit_line(&g_kit, g_kit.lines[0]);
    while (g_kit.tree.give_count < DESIGNFIT_LINES) designpath_kit_give(&g_kit, DOOR_LIST, EVENT_LET_IN, EVENT_COUNTED);
    CHECK(test, answers());
    g_kit.tree.line_count++;
    CHECK(test, !answers());
    g_kit.tree.line_count--;
    g_kit.tree.give_count++;
    CHECK(test, !answers());
    g_kit.tree.give_count--;
    designpath_kit_part_below(&g_kit, DOOR_CLUB);
    CHECK(test, !answers());
}

static void t_a_design_without_its_rows_is_refused(ctest_t *test) {
    static designpath_field fields[DESIGNPATH_FIELDS + 1];
    designpath_kit_door(&g_kit);
    g_kit.tree.gives = NULL;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.tree.lines = NULL;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.tree.parts = NULL;
    CHECK(test, !answers());
    designpath_kit_door(&g_kit);
    g_kit.design = (designpath_design){.tree = &g_kit.tree, .field_count = 1};
    CHECK(test, !answers());
    g_kit.design = (designpath_design){.tree = &g_kit.tree, .fields = fields, .field_count = DESIGNPATH_FIELDS};
    CHECK(test, answers());
    g_kit.design.field_count++;
    CHECK(test, !answers());
    g_kit.design = (designpath_design){.tree = NULL};
    CHECK(test, !answers());
}

static void t_an_event_above_a_limit_is_refused(ctest_t *test) {
    static const uint32_t fields[DESIGNPATH_EVENT_FIELDS + 1] = {0};
    designpath_event events[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN},
                                 {.role = DESIGNPATH_THEN, .event = EVENT_OPEN, .fields = fields, .field_count = DESIGNPATH_EVENT_FIELDS}};
    designpath_kit_door(&g_kit);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 2)->verdict, DESIGNPATH_POSSIBLE);
    events[1].field_count++;
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 2)->verdict, DESIGNPATH_NO_VERDICT);
    events[1] = (designpath_event){.role = (designpath_role)(DESIGNPATH_NEVER + 1), .event = EVENT_OPEN};
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 2)->verdict, DESIGNPATH_NO_VERDICT);
}

static void t_an_example_that_asks_nothing_is_refused(ctest_t *test) {
    static const uint32_t nameless[] = {DESIGNFIT_NONE};
    designpath_event events[DESIGNPATH_EVENTS + 1] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN}};
    for (uint32_t place = 1; place <= DESIGNPATH_EVENTS; place++) events[place] = (designpath_event){.role = DESIGNPATH_THEN, .event = EVENT_OPEN};
    designpath_kit_door(&g_kit);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, DESIGNPATH_EVENTS)->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, DESIGNPATH_EVENTS + 1)->verdict, DESIGNPATH_NO_VERDICT);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 1)->verdict, DESIGNPATH_NO_VERDICT);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events + 1, 1)->verdict, DESIGNPATH_NO_VERDICT);
    events[2].field_count = 1;
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 3)->verdict, DESIGNPATH_NO_VERDICT);
    events[2].fields = nameless;
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 3)->verdict, DESIGNPATH_NO_VERDICT);
    events[2] = (designpath_event){.role = DESIGNPATH_WHEN, .event = EVENT_SCAN};
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 3)->verdict, DESIGNPATH_NO_VERDICT);
}

CTEST_SUITE("designpath_whole", {"the_order_of_the_modules_changes_no_answer", t_the_order_of_the_modules_changes_no_answer},
            {"1024_steps_are_followed_and_one_more_is_not", t_1024_steps_are_followed_and_one_more_is_not},
            {"the_same_line_twice_is_one_step", t_the_same_line_twice_is_one_step},
            {"64_modules_and_32_examples_end_or_say_that_they_did_not", t_64_modules_and_32_examples_end_or_say_that_they_did_not},
            {"a_way_longer_than_64_names_its_first_64", t_a_way_longer_than_64_names_its_first_64},
            {"more_than_64_lost_events_are_counted", t_more_than_64_lost_events_are_counted},
            {"more_than_64_unknown_fields_are_counted", t_more_than_64_unknown_fields_are_counted},
            {"an_own_ancestor_ends", t_an_own_ancestor_ends},
            {"a_design_that_names_nothing_is_refused", t_a_design_that_names_nothing_is_refused},
            {"a_design_above_a_limit_is_refused", t_a_design_above_a_limit_is_refused},
            {"a_design_without_its_rows_is_refused", t_a_design_without_its_rows_is_refused},
            {"an_event_above_a_limit_is_refused", t_an_event_above_a_limit_is_refused},
            {"an_example_that_asks_nothing_is_refused", t_an_example_that_asks_nothing_is_refused})
