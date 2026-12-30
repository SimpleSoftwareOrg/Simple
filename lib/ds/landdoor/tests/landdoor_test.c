#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/tests/landdoor_kit.h"

enum { FIRST = 200, SECOND = 300, THIRD = 400, LAST = 500 };

static landdoor g_door;

static const landdoor_reason g_shutting[] = {LANDDOOR_OTHER_WRITER, LANDDOOR_OLD_NUMBER, LANDDOOR_ONE_COPY,
                                             LANDDOOR_WRONG_TREE,   LANDDOOR_STOPPED,    LANDDOOR_ANSWER_WITHDRAWN};

static void check_held(ctest_t *test, landdoor_reason reason, landdoor_word word, uint32_t since_s) {
    landdoor_held held = landdoor_kit_held(&g_door, reason);
    CHECK_EQ_U64(test, held.reason, reason);
    CHECK_EQ_U64(test, held.word, word);
    CHECK_EQ_U64(test, held.since_s, since_s);
}

static void t_a_start_lands_nothing_until_both_facts_are_there(ctest_t *test) {
    memset(&g_door, 0, sizeof g_door);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_start(&g_door, FIRST), LANDDOOR_APPLIED);
    check_held(test, LANDDOOR_OTHER_WRITER, LANDDOOR_NOT_TOLD, FIRST);
    check_held(test, LANDDOOR_ONE_COPY, LANDDOOR_NOT_TOLD, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, LANDDOOR_OTHER_WRITER), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, LANDDOOR_ONE_COPY), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_the_second_copy_alone_does_not_open(ctest_t *test) {
    memset(&g_door, 0, sizeof g_door);
    CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, LANDDOOR_ONE_COPY), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, LANDDOOR_OTHER_WRITER), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_a_later_start_asks_for_both_again(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    CHECK_EQ_U64(test, landdoor_kit_start(&g_door, SECOND), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    check_held(test, LANDDOOR_OTHER_WRITER, LANDDOOR_NOT_TOLD, SECOND);
    check_held(test, LANDDOOR_ONE_COPY, LANDDOOR_NOT_TOLD, SECOND);
}

static void t_a_start_keeps_what_was_told_before(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_begin(&g_door, LANDDOOR_ONE_COPY, FIRST);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_STOPPED, FIRST);
    (void)landdoor_kit_start(&g_door, SECOND);
    check_held(test, LANDDOOR_OTHER_WRITER, LANDDOOR_NOT_TOLD, SECOND);
    check_held(test, LANDDOOR_ONE_COPY, LANDDOOR_HOLDS, FIRST);
    check_held(test, LANDDOOR_STOPPED, LANDDOOR_HOLDS, FIRST);
}

static void t_what_was_not_told_begins_when_it_is_told(ctest_t *test) {
    memset(&g_door, 0, sizeof g_door);
    (void)landdoor_kit_start(&g_door, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_begin(&g_door, LANDDOOR_OTHER_WRITER, SECOND), LANDDOOR_APPLIED);
    check_held(test, LANDDOOR_OTHER_WRITER, LANDDOOR_HOLDS, SECOND);
}

static void t_each_of_six_reasons_shuts_the_door(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof g_shutting / sizeof g_shutting[0]; index++) {
        CHECK(test, landdoor_kit_open(&g_door));
        CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
        CHECK_EQ_U64(test, landdoor_kit_begin(&g_door, g_shutting[index], FIRST), LANDDOOR_APPLIED);
        CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
        check_held(test, g_shutting[index], LANDDOOR_HOLDS, FIRST);
    }
}

static void t_two_reasons_need_two_openings(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_begin(&g_door, LANDDOOR_OLD_NUMBER, FIRST);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_STOPPED, SECOND);
    CHECK_EQ_U64(test, landdoor_kit_person(&g_door, LANDDOOR_STOPPED), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    check_held(test, LANDDOOR_OLD_NUMBER, LANDDOOR_HOLDS, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, LANDDOOR_OLD_NUMBER), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_the_machine_cannot_open_what_a_person_must_open(ctest_t *test) {
    static const landdoor_reason reasons[] = {LANDDOOR_STOPPED, LANDDOOR_WRONG_TREE};
    for (uint32_t index = 0; index < sizeof reasons / sizeof reasons[0]; index++) {
        CHECK(test, landdoor_kit_open(&g_door));
        (void)landdoor_kit_begin(&g_door, reasons[index], FIRST);
        CHECK_EQ_U64(test, landdoor_kit_gone(&g_door, reasons[index]), LANDDOOR_ONLY_A_PERSON);
        CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
        CHECK_EQ_U64(test, landdoor_kit_person(&g_door, reasons[index]), LANDDOOR_APPLIED);
        CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
    }
}

static void t_only_repairs_when_good_is_far_behind(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    CHECK_EQ_U64(test, landdoor_kit_begin(&g_door, LANDDOOR_GOOD_BEHIND, FIRST), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_ONLY_REPAIRS);
    check_held(test, LANDDOOR_GOOD_BEHIND, LANDDOOR_HOLDS, FIRST);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_ONE_COPY, SECOND);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    (void)landdoor_kit_gone(&g_door, LANDDOOR_ONE_COPY);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_ONLY_REPAIRS);
    (void)landdoor_kit_gone(&g_door, LANDDOOR_GOOD_BEHIND);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_look_gives_all_reasons_with_their_times(ctest_t *test) {
    landdoor_view view;
    CHECK(test, landdoor_kit_open(&g_door));
    for (uint32_t reason = LANDDOOR_GOOD_BEHIND; reason != LANDDOOR_NO_REASON; reason--) {
        (void)landdoor_kit_begin(&g_door, (landdoor_reason)reason, FIRST + reason);
    }
    landdoor_look(&g_door, &view);
    CHECK_EQ_U64(test, view.count, LANDDOOR_GOOD_BEHIND);
    for (uint32_t index = 0; index < view.count; index++) {
        CHECK_EQ_U64(test, view.held[index].reason, index + 1u);
        CHECK_EQ_U64(test, view.held[index].since_s, FIRST + index + 1u);
    }
}

static void t_a_reason_that_comes_back_begins_anew(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_begin(&g_door, LANDDOOR_ONE_COPY, FIRST);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_ONE_COPY, SECOND);
    check_held(test, LANDDOOR_ONE_COPY, LANDDOOR_HOLDS, FIRST);
    (void)landdoor_kit_gone(&g_door, LANDDOOR_ONE_COPY);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_ONE_COPY, THIRD);
    check_held(test, LANDDOOR_ONE_COPY, LANDDOOR_HOLDS, THIRD);
    CHECK_EQ_U64(test, landdoor_kit_start(&g_door, LAST), LANDDOOR_APPLIED);
}

CTEST_SUITE("landdoor",
            {"a_start_lands_nothing_until_both_facts_are_there", t_a_start_lands_nothing_until_both_facts_are_there},
            {"the_second_copy_alone_does_not_open", t_the_second_copy_alone_does_not_open},
            {"a_later_start_asks_for_both_again", t_a_later_start_asks_for_both_again},
            {"a_start_keeps_what_was_told_before", t_a_start_keeps_what_was_told_before},
            {"what_was_not_told_begins_when_it_is_told", t_what_was_not_told_begins_when_it_is_told},
            {"each_of_six_reasons_shuts_the_door", t_each_of_six_reasons_shuts_the_door},
            {"two_reasons_need_two_openings", t_two_reasons_need_two_openings},
            {"the_machine_cannot_open_what_a_person_must_open", t_the_machine_cannot_open_what_a_person_must_open},
            {"only_repairs_when_good_is_far_behind", t_only_repairs_when_good_is_far_behind},
            {"look_gives_all_reasons_with_their_times", t_look_gives_all_reasons_with_their_times},
            {"a_reason_that_comes_back_begins_anew", t_a_reason_that_comes_back_begins_anew})
