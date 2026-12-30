#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_kit.h"

static void t_r7_without_proof_it_is_an_ordinary_fault(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    itemup_kit_twelve();
    trouble.proof.kind = ITEMUP_NO_PROOF;
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_ORDINARY_FAULT);
    CHECK(test, itemup_kit_acts("............"));
    trouble.proof.kind = ITEMUP_FAILING_EXAMPLE;
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_ORDINARY_FAULT);
    trouble.proof.kind = ITEMUP_MEASUREMENT;
    memset(trouble.proof.paper, 0, sizeof trouble.proof.paper);
    trouble.proof.example = 4;
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_ORDINARY_FAULT);
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->trouble.ups, 0);
}

static void t_a_measurement_or_a_failing_example_is_proof(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    itemup_kit_twelve();
    memset(trouble.proof.paper, 0, sizeof trouble.proof.paper);
    trouble.proof.paper[ITEMUP_HASH_BYTES - 1] = 1;
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_GOES_UP);
    memset(&trouble.proof, 0, sizeof trouble.proof);
    trouble.proof.kind = ITEMUP_FAILING_EXAMPLE;
    trouble.proof.example = 4;
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_GOES_UP);
}

static void t_each_of_the_five_problems_goes_up(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    itemup_kit_twelve();
    for (uint32_t problem = ITEMUP_NOT_POSSIBLE; problem <= ITEMUP_FOLDER_NOT_GIVEN; problem++) {
        trouble.problem = (itemup_problem)problem;
        CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_GOES_UP);
        CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->trouble.problem, problem);
    }
}

static void t_only_its_own_branch_stops(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    const itemup_answer *answer;
    itemup_kit_twelve();
    answer = itemup_kit_raise(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_GOES_UP);
    CHECK(test, itemup_kit_acts("DP..PPP....."));
    CHECK(test, itemup_kit_waits("............"));
    CHECK(test, itemup_kit_is(&answer->trouble.item, 2) && itemup_kit_is(&answer->trouble.level, 1));
    CHECK_EQ_U64(test, answer->trouble.ups, 1);
    CHECK_EQ_U64(test, answer->question_count, 0);
}

static void t_a_last_part_stops_alone(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(9);
    itemup_kit_twelve();
    CHECK(test, itemup_kit_is(&itemup_kit_raise(&trouble)->trouble.level, 3));
    CHECK(test, itemup_kit_acts("..D.....P..."));
}

static void t_what_is_closed_does_not_pause(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    itemup_kit_twelve();
    itemup_kit_close(6, ITEMBOOK_DONE);
    (void)itemup_kit_raise(&trouble);
    CHECK(test, itemup_kit_acts("DP..P.P....."));
}

static void t_at_the_root_it_is_a_question(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(1);
    const itemup_answer *answer;
    itemup_kit_twelve();
    answer = itemup_kit_raise(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_ASKS);
    CHECK_EQ_U64(test, answer->trouble.ups, 0);
    CHECK(test, itemup_kit_is(&answer->trouble.level, 1));
    CHECK(test, itemup_kit_acts("PPPPPPPPPPPP"));
}

static void t_the_fourth_time_asks_the_person(ctest_t *test) {
    itemup_trouble trouble = itemup_kit_trouble(5);
    itemup_kit_twelve();
    for (uint32_t time = 1; time <= ITEMUP_TIMES_MOST; time++) {
        const itemup_answer *answer = itemup_kit_raise(&trouble);
        CHECK_EQ_U64(test, answer->word, ITEMUP_GOES_UP);
        CHECK_EQ_U64(test, answer->trouble.ups, time);
        trouble = answer->trouble;
    }
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->word, ITEMUP_ASKS);
    CHECK_EQ_U64(test, itemup_kit_raise(&trouble)->trouble.ups, ITEMUP_TIMES_MOST);
    CHECK(test, itemup_kit_is(&itemup_kit_raise(&trouble)->trouble.level, 5));
    CHECK(test, itemup_kit_acts("....P......."));
}

CTEST_SUITE("itemup_raise", {"r7_without_proof_it_is_an_ordinary_fault", t_r7_without_proof_it_is_an_ordinary_fault},
            {"a_measurement_or_a_failing_example_is_proof", t_a_measurement_or_a_failing_example_is_proof},
            {"each_of_the_five_problems_goes_up", t_each_of_the_five_problems_goes_up},
            {"only_its_own_branch_stops", t_only_its_own_branch_stops}, {"a_last_part_stops_alone", t_a_last_part_stops_alone},
            {"what_is_closed_does_not_pause", t_what_is_closed_does_not_pause},
            {"at_the_root_it_is_a_question", t_at_the_root_it_is_a_question},
            {"the_fourth_time_asks_the_person", t_the_fourth_time_asks_the_person})
