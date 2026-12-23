#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/clone/clone.h"
#include "systems/factory_work/run/steps/steps.h"

static const uint64_t last_run = ((uint64_t)1 << STEPS_SHIFT) - 1u;

static void check_round_trip(ctest_t *test, uint64_t run_id) {
    for (uint32_t field = 1; field <= STEPS_FIELD_MAX; field++) {
        uint8_t number = field & UINT8_MAX;
        uint64_t step = steps_id(run_id, number);
        CHECK(test, step != 0u);
        CHECK_EQ_U64(test, steps_field(step), field);
        CHECK_EQ_U64(test, steps_run(step), run_id);
        CHECK(test, steps_is(step, number, number));
    }
}

static void t_every_field_round_trips(ctest_t *test) {
    check_round_trip(test, 1u);
    check_round_trip(test, 12345u);
    check_round_trip(test, last_run);
}

static void t_bad_runs_and_fields_give_no_step(ctest_t *test) {
    CHECK_EQ_U64(test, steps_id(0u, STEPS_HARVEST), 0u);
    CHECK_EQ_U64(test, steps_id(last_run + 1u, STEPS_HARVEST), 0u);
    CHECK_EQ_U64(test, steps_id(UINT64_MAX, STEPS_HARVEST), 0u);
    CHECK_EQ_U64(test, steps_id(1u, 0u), 0u);
    CHECK_EQ_U64(test, steps_id(1u, STEPS_FIELD_MAX + 1u), 0u);
    CHECK_EQ_U64(test, steps_id(1u, UINT8_MAX), 0u);
}

static void check_no_step(ctest_t *test, uint64_t other) {
    CHECK_EQ_U64(test, steps_field(other), 0u);
    CHECK_EQ_U64(test, steps_run(other), 0u);
    CHECK(test, !steps_is(other, 0u, UINT8_MAX));
}

static void t_other_ids_are_no_steps(ctest_t *test) {
    uint64_t step = steps_id(7u, STEPS_PULL);
    check_no_step(test, 0u);
    check_no_step(test, 7u);
    check_no_step(test, last_run);
    check_no_step(test, step | ((uint64_t)1 << 63));
    check_no_step(test, (step & ~((uint64_t)1 << STEPS_MARK_SHIFT)) | ((uint64_t)1 << 63));
    check_no_step(test, ((uint64_t)1 << STEPS_MARK_SHIFT) | 7u);
    check_no_step(test, step - 7u);
}

static void t_a_range_holds_its_ends_only(ctest_t *test) {
    CHECK(test, steps_is(steps_id(7u, STEPS_PUBLISH_FIRST), STEPS_PUBLISH_FIRST, STEPS_PUBLISH_LAST));
    CHECK(test, steps_is(steps_id(7u, STEPS_PUBLISH_LAST), STEPS_PUBLISH_FIRST, STEPS_PUBLISH_LAST));
    CHECK(test, !steps_is(steps_id(7u, STEPS_PUBLISH_FIRST - 1u), STEPS_PUBLISH_FIRST, STEPS_PUBLISH_LAST));
    CHECK(test, !steps_is(steps_id(7u, STEPS_PUBLISH_LAST + 1u), STEPS_PUBLISH_FIRST, STEPS_PUBLISH_LAST));
}

static void t_clone_and_brief_steps_are_the_same_ids(ctest_t *test) {
    for (uint32_t step = 0; step <= CLONE_STEP_GATE; step++) {
        uint8_t field = (STEPS_CLONE_FIRST + step) & UINT8_MAX;
        CHECK_EQ_U64(test, steps_id(1000u, field), clone_step_id(1000u, step & UINT8_MAX));
    }
    for (uint32_t step = CLONE_STEP_APPLY; step <= CLONE_STEP_DIFF; step++) {
        uint8_t field = (STEPS_FOLLOW_FIRST + step - CLONE_STEP_APPLY) & UINT8_MAX;
        CHECK_EQ_U64(test, steps_id(1000u, field), clone_step_id(1000u, step & UINT8_MAX));
    }
    for (uint32_t step = 0; step < BRIEF_STEPS; step++) {
        uint8_t field = (STEPS_BRIEF_FIRST + step) & UINT8_MAX;
        CHECK_EQ_U64(test, steps_id(1000u, field), brief_step_id(1000u, step & UINT8_MAX));
    }
    CHECK_EQ_U64(test, STEPS_CLONE_LAST, STEPS_CLONE_FIRST + CLONE_STEP_GATE);
    CHECK_EQ_U64(test, STEPS_FOLLOW_LAST, STEPS_FOLLOW_FIRST + CLONE_STEP_DIFF - CLONE_STEP_APPLY);
    CHECK_EQ_U64(test, STEPS_BRIEF_LAST, STEPS_BRIEF_FIRST + BRIEF_STEPS - 1u);
    CHECK_EQ_U64(test, STEPS_DISK, 42u);
}

CTEST_SUITE("steps",
            {"every_field_round_trips", t_every_field_round_trips},
            {"bad_runs_and_fields_give_no_step", t_bad_runs_and_fields_give_no_step},
            {"other_ids_are_no_steps", t_other_ids_are_no_steps},
            {"a_range_holds_its_ends_only", t_a_range_holds_its_ends_only},
            {"clone_and_brief_steps_are_the_same_ids", t_clone_and_brief_steps_are_the_same_ids})
