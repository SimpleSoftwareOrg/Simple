#include "ctest/ctest.h"
#include "lib/ds/designpath/tests/designpath_kit.h"

static designpath_kit g_kit;

static designpath_place lost_at(uint32_t part, uint32_t event, uint32_t partner) {
    return (designpath_place){designpath_kit_name(part), event, partner == DESIGNFIT_NONE ? DESIGNFIT_NONE : designpath_kit_name(partner)};
}

static void loses_only(ctest_t *test, uint32_t now, designpath_place wanted) {
    const designpath_answer *answer = designpath_kit_ask(&g_kit, now, DESIGNPATH_NEVER, EVENT_COUNTED);
    CHECK_EQ_U64(test, answer->lost.count, 1);
    CHECK_EQ_U64(test, answer->lost.named[0].module, wanted.module);
    CHECK_EQ_U64(test, answer->lost.named[0].event, wanted.event);
    CHECK_EQ_U64(test, answer->lost.named[0].partner, wanted.partner);
}

static void t_a_missing_hand_over_names_the_module_where_it_stops(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_BOOK, EVENT_ASKED, DESIGNFIT_IN);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_STUCK);
    CHECK_EQ_U64(test, answer->last, designpath_kit_name(DOOR_ENTRY));
    CHECK_EQ_U64(test, answer->missing, 1);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_ASKED, DOOR_BOOK));
}

static void t_an_event_lost_between_levels_names_the_part_without_it(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_DOOR, EVENT_LET_IN, DESIGNFIT_OUT);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_LET_IN, DOOR_DOOR));
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_LIST, EVENT_LET_IN, DESIGNFIT_IN);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_LET_IN, DOOR_LIST));
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_CLUB, EVENT_OPEN, DESIGNFIT_OUT);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_LOCK, EVENT_OPEN, DOOR_CLUB));
}

static void t_an_event_now_that_no_child_takes_is_lost(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_ENTRY, EVENT_SCAN, DESIGNFIT_IN);
    loses_only(test, EVENT_SCAN, (designpath_place){DESIGNFIT_NONE, EVENT_SCAN, designpath_kit_name(DOOR_DOOR)});
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_NEVER, EVENT_COUNTED)->verdict, DESIGNPATH_STUCK);
}

static void t_an_event_now_may_come_from_inside(ctest_t *test) {
    designpath_kit_door(&g_kit);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_ANSWERED, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->verdict, DESIGNPATH_POSSIBLE);
    CHECK_EQ_U64(test, answer->expected[0].way.count, 2);
    designpath_kit_drop(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, DESIGNFIT_IN);
    loses_only(test, EVENT_ANSWERED, lost_at(DOOR_BOOK, EVENT_ANSWERED, DOOR_ENTRY));
}

static void t_an_event_goes_down_into_a_brother(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_link(&g_kit, DOOR_LIST, EVENT_OTHER, DOOR_DOOR);
    designpath_kit_give(&g_kit, DOOR_LIST, EVENT_LET_IN, EVENT_OTHER);
    loses_only(test, EVENT_LET_IN, lost_at(DOOR_LIST, EVENT_OTHER, DOOR_DOOR));
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_LOCK, .event = EVENT_OTHER, .partner = DOOR_DOOR, .way = DESIGNFIT_IN});
    designpath_kit_give(&g_kit, DOOR_LOCK, EVENT_OTHER, EVENT_OPEN);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_LET_IN, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->expected[0].way.count, 2);
    CHECK_EQ_U64(test, answer->lost.count, 0);
}

static void t_an_event_does_not_skip_a_level(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_link(&g_kit, DOOR_LIST, EVENT_OTHER, DOOR_LOCK);
    designpath_kit_give(&g_kit, DOOR_LIST, EVENT_LET_IN, EVENT_OTHER);
    loses_only(test, EVENT_LET_IN, lost_at(DOOR_LIST, EVENT_OTHER, DOOR_LOCK));
    designpath_kit_door(&g_kit);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_OTHER, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_OUT});
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_SCAN, EVENT_OTHER);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_OTHER, DESIGNFIT_NONE));
}

static void t_an_event_from_another_brother_is_not_taken(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_BOOK, EVENT_ASKED, DESIGNFIT_IN);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_BOOK, .event = EVENT_ASKED, .partner = DOOR_LOCK, .way = DESIGNFIT_IN});
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_ASKED, DOOR_BOOK));
}

static void t_an_event_given_without_a_line_is_lost(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_give(&g_kit, DOOR_LIST, EVENT_LET_IN, EVENT_OTHER);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_LIST, EVENT_OTHER, DESIGNFIT_NONE));
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OTHER)->verdict, DESIGNPATH_POSSIBLE);
}

static void t_an_event_lost_twice_is_named_once(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_SCAN, EVENT_OTHER);
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_OTHER);
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_OTHER, DESIGNFIT_NONE));
}

static void t_an_event_lost_on_two_ways_names_both(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_OTHER, .partner = DOOR_BOOK, .way = DESIGNFIT_OUT});
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_OTHER, .partner = DOOR_LOCK, .way = DESIGNFIT_OUT});
    designpath_kit_give(&g_kit, DOOR_ENTRY, EVENT_SCAN, EVENT_OTHER);
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->lost.count, 2);
    CHECK(test, designpath_kit_is_at(&answer->lost, 0, lost_at(DOOR_ENTRY, EVENT_OTHER, DOOR_LOCK)));
    CHECK(test, designpath_kit_is_at(&answer->lost, 1, lost_at(DOOR_ENTRY, EVENT_OTHER, DOOR_BOOK)));
}

static void t_two_senders_of_the_event_now_are_both_named(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_BOOK, .event = EVENT_OTHER, .partner = DOOR_ENTRY, .way = DESIGNFIT_OUT});
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_LOCK, .event = EVENT_OTHER, .partner = DOOR_ENTRY, .way = DESIGNFIT_OUT});
    const designpath_answer *answer = designpath_kit_ask(&g_kit, EVENT_OTHER, DESIGNPATH_THEN, EVENT_OPEN);
    CHECK_EQ_U64(test, answer->lost.count, 2);
    CHECK(test, designpath_kit_is_at(&answer->lost, 0, lost_at(DOOR_LOCK, EVENT_OTHER, DOOR_ENTRY)));
    CHECK(test, designpath_kit_is_at(&answer->lost, 1, lost_at(DOOR_BOOK, EVENT_OTHER, DOOR_ENTRY)));
}

static void t_a_record_does_not_hide_a_loss(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_REFUSED, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_OUT});
    loses_only(test, EVENT_SCAN, lost_at(DOOR_ENTRY, EVENT_REFUSED, DESIGNFIT_NONE));
}

static void t_an_upper_part_only_repeats_what_its_children_give(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_give(&g_kit, DOOR_DOOR, EVENT_SCAN, EVENT_OTHER);
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OTHER)->verdict, DESIGNPATH_UNKNOWN);
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_OPEN)->lost.count, 0);
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_LET_IN, DESIGNPATH_THEN, EVENT_COUNTED)->steps, 2);
}

static void t_a_record_of_an_upper_part_is_no_loss(ctest_t *test) {
    designpath_kit_door(&g_kit);
    designpath_kit_drop(&g_kit, DOOR_DOOR, EVENT_LET_IN, DESIGNFIT_OUT);
    designpath_kit_line(&g_kit, (designfit_line){.part = DOOR_DOOR, .event = EVENT_LET_IN, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    CHECK_EQ_U64(test, designpath_kit_ask(&g_kit, EVENT_SCAN, DESIGNPATH_THEN, EVENT_LET_IN)->lost.count, 0);
}

CTEST_SUITE("designpath_hand",
            {"a_missing_hand_over_names_the_module_where_it_stops", t_a_missing_hand_over_names_the_module_where_it_stops},
            {"an_event_lost_between_levels_names_the_part_without_it",
             t_an_event_lost_between_levels_names_the_part_without_it},
            {"an_event_now_that_no_child_takes_is_lost", t_an_event_now_that_no_child_takes_is_lost},
            {"an_event_now_may_come_from_inside", t_an_event_now_may_come_from_inside},
            {"an_event_goes_down_into_a_brother", t_an_event_goes_down_into_a_brother},
            {"an_event_does_not_skip_a_level", t_an_event_does_not_skip_a_level},
            {"an_event_from_another_brother_is_not_taken", t_an_event_from_another_brother_is_not_taken},
            {"an_event_given_without_a_line_is_lost", t_an_event_given_without_a_line_is_lost},
            {"an_event_lost_twice_is_named_once", t_an_event_lost_twice_is_named_once},
            {"an_event_lost_on_two_ways_names_both", t_an_event_lost_on_two_ways_names_both},
            {"two_senders_of_the_event_now_are_both_named", t_two_senders_of_the_event_now_are_both_named},
            {"a_record_does_not_hide_a_loss", t_a_record_does_not_hide_a_loss},
            {"an_upper_part_only_repeats_what_its_children_give", t_an_upper_part_only_repeats_what_its_children_give},
            {"a_record_of_an_upper_part_is_no_loss", t_a_record_of_an_upper_part_is_no_loss})
