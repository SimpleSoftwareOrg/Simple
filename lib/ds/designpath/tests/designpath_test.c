#include "ctest/ctest.h"
#include "lib/ds/designpath/tests/designpath_kit.h"

enum { TICKET = 1, REASON, DOOR_NUMBER, WAY = 4 };

static designpath_kit g_kit;

static designpath_place at(uint32_t part, uint32_t event) {
    return (designpath_place){designpath_kit_name(part), event, DESIGNFIT_NONE};
}

static void t_an_example_through_four_modules_gives_the_shortest_way(ctest_t *test) {
    static const designpath_kit_part parts[WAY] = {DOOR_ENTRY, DOOR_BOOK, DOOR_ENTRY, DOOR_LOCK};
    static const designpath_kit_event events[WAY] = {EVENT_SCAN, EVENT_ASKED, EVENT_ANSWERED, EVENT_UNLOCK};
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, answer->expected_count, 1);
    CHECK_EQ_U64(test, answer->expected[0].event, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->expected[0].way.count, WAY);
    CHECK_EQ_U64(test, answer->last, designpath_kit_name(DOOR_LOCK));
    for (uint32_t place = 0; place < WAY; place++) CHECK(test, designpath_kit_is_at(&answer->expected[0].way, place, at(parts[place], events[place])));
    CHECK(test, !answer->has_ring && answer->lost.count == 0 && answer->forbidden.count == 0 && answer->missing == 0);
}

static void line_of_four(void) {
    designpath_kit_clear(&g_kit);
    for (uint32_t part = 0; part < WAY + 2; part++) designpath_kit_part_below(&g_kit, DESIGNFIT_NONE);
    designpath_kit_line(&g_kit, (designfit_line){.part = 0, .event = 1, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_IN});
    for (uint32_t part = 0; part + 1u < WAY; part++) {
        designpath_kit_link(&g_kit, part, part + 2u, part + 1u);
        designpath_kit_give(&g_kit, part, part + 1u, part + 2u);
    }
    designpath_kit_line(&g_kit, (designfit_line){.part = WAY - 1, .event = 9, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    designpath_kit_give(&g_kit, WAY - 1, WAY, 9);
}

static void t_a_shorter_way_is_told_before_a_longer_one(ctest_t *test) {
    line_of_four();
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9)->expected[0].way.count, WAY);
    designpath_kit_link(&g_kit, 1, 8, WAY - 1);
    designpath_kit_give(&g_kit, 1, 2, 8);
    designpath_kit_give(&g_kit, WAY - 1, 8, 9);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9);
    CHECK_EQ_U64(test, answer->expected[0].way.count, 3);
    CHECK(test, designpath_kit_is_at(&answer->expected[0].way, 2, at(WAY - 1, 8)));
}

static void t_of_two_equal_ways_the_smaller_event_then_name_is_told(ctest_t *test) {
    line_of_four();
    designpath_kit_link(&g_kit, 0, 8, WAY);
    designpath_kit_link(&g_kit, WAY, 3, 2);
    designpath_kit_give(&g_kit, 0, 1, 8);
    designpath_kit_give(&g_kit, WAY, 8, 3);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9);
    CHECK_EQ_U64(test, answer->expected[0].way.count, WAY);
    CHECK(test, designpath_kit_is_at(&answer->expected[0].way, 1, at(1, 2)));
    designpath_kit_link(&g_kit, 0, 2, WAY + 1);
    designpath_kit_link(&g_kit, WAY + 1, 3, 2);
    designpath_kit_give(&g_kit, WAY + 1, 2, 3);
    CHECK(test, designpath_kit_is_at(&designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9)->expected[0].way, 1, at(WAY + 1, 2)));
}

static void t_an_event_that_nobody_gives_is_stuck(ctest_t *test) {
    static const designpath_event events[] = {{.role = DESIGNPATH_THEN, .event = EVENT_OTHER},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_COUNTED},
                                              {.role = DESIGNPATH_WHEN, .event = EVENT_LET_IN},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_LET_IN}};
    designpath_kit_door(&g_kit);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_LIST, .event = EVENT_OTHER, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, 4);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_STUCK);
    CHECK_EQ_U64(test, answer->last, designpath_kit_name(DOOR_LIST));
    CHECK_EQ_U64(test, answer->expected_count, 3);
    CHECK_EQ_U64(test, answer->missing, 2);
    CHECK(test, answer->expected[0].event == EVENT_OTHER && answer->expected[0].way.count == 0);
    CHECK(test, answer->expected[1].event == EVENT_COUNTED && answer->expected[1].way.count == 1);
    CHECK(test, answer->expected[2].event == EVENT_LET_IN && answer->expected[2].way.count == 0);
}

static void t_an_event_now_that_nobody_takes_is_stuck(ctest_t *test) {
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_REFUSED, DESIGNPATH_NEVER, EVENT_LET_IN);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_STUCK);
    CHECK_EQ_U64(test, answer->last, DESIGNFIT_NONE);
    CHECK_EQ_U64(test, answer->missing, 0);
}

static void t_a_forbidden_event_names_the_modules_that_must_decide(ctest_t *test) {
    static const designpath_event events[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_REFUSED},
                                              {.role = DESIGNPATH_NEVER, .event = EVENT_LET_IN},
                                              {.role = DESIGNPATH_NEVER, .event = EVENT_SCAN}};
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, 4);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, answer->forbidden.count, 1);
    CHECK(test, designpath_kit_is_at(&answer->forbidden, 0, at(DOOR_ENTRY, EVENT_LET_IN)));
    designpath_kit_link(&g_kit, DOOR_BOOK, EVENT_LET_IN, DOOR_LOCK);
    designpath_kit_give(&g_kit, DOOR_BOOK, EVENT_ASKED, EVENT_LET_IN);
    answer = designpath_kit_follow(&g_kit, events, 4);
    CHECK_EQ_U64(test, answer->forbidden.count, 2);
    CHECK(test, designpath_kit_is_at(&answer->forbidden, 0, at(DOOR_BOOK, EVENT_LET_IN)));
    CHECK(test, designpath_kit_is_at(&answer->forbidden, 1, at(DOOR_ENTRY, EVENT_LET_IN)));
}

static void t_the_event_now_counts_only_when_a_module_gives_it_again(ctest_t *test) {
    static const designpath_event events[] = {{.role = DESIGNPATH_NEVER, .event = EVENT_ANSWERED},
                                              {.role = DESIGNPATH_WHEN, .event = EVENT_ANSWERED},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_ANSWERED}};
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, 3);
    CHECK(test, answer->verdict == DESIGNPATH_STUCK && answer->forbidden.count == 0);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_ASKED);
    answer = designpath_kit_follow(&g_kit, events, 3);
    CHECK(test, answer->verdict == DESIGNPATH_POSSIBLE && answer->expected[0].way.count == 2);
    CHECK_EQ_U64(test, answer->forbidden.count, 1);
    CHECK(test, designpath_kit_is_at(&answer->forbidden, 0, at(DOOR_BOOK, EVENT_ANSWERED)));
}

static void t_a_ring_ends_and_is_named(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_ASKED);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK(test, answer->has_ring);
    CHECK(test, answer->ring.module == designpath_kit_name(DOOR_BOOK) && answer->ring.event == EVENT_ASKED);
    CHECK(test, !designpath_kit_ask(&g_kit, EVENT_LET_IN, DESIGNPATH_THEN, EVENT_COUNTED)->has_ring);
    g_kit.parts[DOOR_BOOK].outside = true;
    CHECK(test, !designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN)->has_ring);
}

static void t_the_smallest_ring_is_named(ctest_t *test) {
    line_of_four();
    designpath_kit_link(&g_kit, 3, 7, 3);
    designpath_kit_give(&g_kit, 3, 4, 7);
    designpath_kit_give(&g_kit, 3, 7, 7);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9);
    CHECK(test, answer->has_ring && answer->ring.event == 7 && answer->ring.module == designpath_kit_name(3));
    designpath_kit_link(&g_kit, 3, 6, 0);
    designpath_kit_give(&g_kit, 3, 7, 6);
    designpath_kit_give(&g_kit, 0, 6, 6);
    designpath_kit_link(&g_kit, 0, 6, 0);
    answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9);
    CHECK(test, answer->has_ring && answer->ring.event == 6 && answer->ring.module == designpath_kit_name(0));
    designpath_kit_link(&g_kit, 0, 6, 1);
    designpath_kit_give(&g_kit, 1, 6, 6);
    designpath_kit_link(&g_kit, 1, 6, 1);
    answer = designpath_kit_ask(&g_kit, 1, DESIGNPATH_THEN, 9);
    CHECK(test, answer->has_ring && answer->ring.event == 6 && answer->ring.module == designpath_kit_name(1));
}

static void t_an_event_the_design_does_not_know_is_named_first(ctest_t *test) {
    static const uint32_t fields[] = {TICKET};
    static const designpath_event events[] = {{.role = DESIGNPATH_GIVEN, .event = 70, .fields = fields, .field_count = 1},
                                              {.role = DESIGNPATH_WHEN, .event = EVENT_SCAN},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_OPEN},
                                              {.role = DESIGNPATH_NEVER, .event = 71}};
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, 4);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_UNKNOWN);
    CHECK_EQ_U64(test, answer->unknown.count, 2);
    CHECK(test, answer->unknown.named[0].event == 70 && answer->unknown.named[0].field == DESIGNFIT_NONE);
    CHECK(test, answer->unknown.named[1].event == 71 && answer->unknown.named[1].field == DESIGNFIT_NONE);
    CHECK(test, answer->expected_count == 0 && answer->steps == 0);
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, 72, DESIGNPATH_THEN, EVENT_OPEN)->verdict, DESIGNPATH_UNKNOWN);
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, 73)->unknown.named[0].event, 73);
}

static void t_a_field_the_event_does_not_have_is_named(ctest_t *test) {
    static const uint32_t fields[] = {TICKET, REASON, DOOR_NUMBER};
    static const designpath_event events[] = {{.role = DESIGNPATH_WHEN, .event = EVENT_SCAN, .fields = fields, .field_count = 3},
                                              {.role = DESIGNPATH_THEN, .event = EVENT_REFUSED, .fields = fields, .field_count = 2}};
    designpath_kit_door(&g_kit);
    CHECK_EQ_U64(test, designpath_kit_follow(&g_kit, events, 2)->verdict, DESIGNPATH_POSSIBLE);
    designpath_kit_field(&g_kit, EVENT_REFUSED, REASON);
    designpath_kit_field(&g_kit, EVENT_SCAN, REASON);
    designpath_kit_field(&g_kit, EVENT_REFUSED, TICKET);
    const designpath_answer *answer = designpath_kit_follow(&g_kit, events, 2);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_UNKNOWN);
    CHECK_EQ_U64(test, answer->unknown.count, 2);
    CHECK(test, answer->unknown.named[0].event == EVENT_SCAN && answer->unknown.named[0].field == TICKET);
    CHECK(test, answer->unknown.named[1].event == EVENT_SCAN && answer->unknown.named[1].field == DOOR_NUMBER);
}

CTEST_SUITE("designpath",
            {"an_example_through_four_modules_gives_the_shortest_way", t_an_example_through_four_modules_gives_the_shortest_way},
            {"a_shorter_way_is_told_before_a_longer_one", t_a_shorter_way_is_told_before_a_longer_one},
            {"of_two_equal_ways_the_smaller_event_then_name_is_told", t_of_two_equal_ways_the_smaller_event_then_name_is_told},
            {"an_event_that_nobody_gives_is_stuck", t_an_event_that_nobody_gives_is_stuck},
            {"an_event_now_that_nobody_takes_is_stuck", t_an_event_now_that_nobody_takes_is_stuck},
            {"a_forbidden_event_names_the_modules_that_must_decide", t_a_forbidden_event_names_the_modules_that_must_decide},
            {"the_event_now_counts_only_when_a_module_gives_it_again", t_the_event_now_counts_only_when_a_module_gives_it_again},
            {"a_ring_ends_and_is_named", t_a_ring_ends_and_is_named}, {"the_smallest_ring_is_named", t_the_smallest_ring_is_named},
            {"an_event_the_design_does_not_know_is_named_first", t_an_event_the_design_does_not_know_is_named_first},
            {"a_field_the_event_does_not_have_is_named", t_a_field_the_event_does_not_have_is_named})
