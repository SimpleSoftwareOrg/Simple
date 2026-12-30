#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

typedef struct scene {
    bool stop;
    bool boot;
    attemptfile_cause cause;
} scene;

static const char end_name[] = "c1-e1-a7.end";

static keepkit *keeper_died(ctest_t *test) {
    keepkit *kit = keepkit_begin_world("/sim/slow", 0);
    keepkit_clear("/sim/clear");
    kit->box.there = true;
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    for (uint32_t turn = 0; turn < 8u; turn++) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
    simproc_parent_died(&kit->world);
    kit->holder = -1;
    return kit;
}

static void t_settle_writes_one_end(ctest_t *test) {
    static const scene scenes[] = {{false, false, ATTEMPTFILE_CAUSE_LOST},
                                   {false, true, ATTEMPTFILE_CAUSE_REBOOT},
                                   {true, false, ATTEMPTFILE_CAUSE_STOPPED},
                                   {true, true, ATTEMPTFILE_CAUSE_STOPPED}};
    for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
        keepkit *kit = keeper_died(test);
        attemptfile_end end = {0};
        kit->boot += scenes[place].boot ? 1u : 0u;
        if (scenes[place].stop) {
            keepkit_stop();
        }
        CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_RUNS);
        CHECK(test, !keepkit_there(end_name));
        CHECK_EQ_I64(test, keepkit_live(1), BOXKEEP_ENDED);
        CHECK(test, keepkit_end(&end) && keepkit_digest_fits(&end));
        CHECK_EQ_U64(test, end.cause, scenes[place].cause);
        CHECK_EQ_U64(test, kit->box.clears, 2);
        CHECK(test, !keepkit_box_is_there());
        CHECK_EQ_U64(test, keepkit_starts(), 1);
        CHECK_EQ_U64(test, kit->wrong_turns, 0);
    }
}

static void t_settle_twice_changes_no_byte(ctest_t *test) {
    attemptfile_end first = {0};
    attemptfile_end second = {0};
    keepkit *kit = keeper_died(test);
    uint64_t steps;
    CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_live(1), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&first));
    steps = simfs_steps(&kit->disk);
    CHECK_EQ_I64(test, keepkit_settle(0), BOXKEEP_HAS_END);
    CHECK_EQ_U64(test, simfs_steps(&kit->disk), steps);
    CHECK(test, keepkit_end(&second) && memcmp(&first, &second, sizeof first) == 0);
    CHECK_EQ_U64(test, kit->box.clears, 2);
    CHECK_EQ_I64(test, kit->holder, -1);
}

static void t_a_box_that_appears_after_the_keeper_died_is_cleared(ctest_t *test) {
    keepkit *kit = keeper_died(test);
    kit->box.there = false;
    kit->box.appears_ms = keepkit_time() + 2000u;
    CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_live(1), BOXKEEP_ENDED);
    CHECK_EQ_U64(test, kit->box.appears_ms, 0);
}

static void t_settle_beside_a_living_keeper_does_nothing(ctest_t *test) {
    keepkit *kit = keepkit_begin_world("/sim/talk", 0);
    keepkit_clear("/sim/clear");
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_LOCK_BUSY);
    CHECK_EQ_I64(test, kit->holder, 0);
    CHECK_EQ_U64(test, kit->box.clears, 0);
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
}

static void refused(ctest_t *test, boxkeep_rc result) {
    CHECK_EQ_I64(test, keepkit_settle(1), result);
    CHECK_EQ_I64(test, keepkit_now()->holder, -1);
    CHECK_EQ_U64(test, keepkit_now()->box.clears, 0);
    CHECK(test, !keepkit_there(end_name));
}

static void t_settle_without_an_order_writes_nothing(ctest_t *test) {
    (void)keeper_died(test);
    keepkit_put("c1-e1-a7.order", "boxorder 1\n", 11);
    refused(test, BOXKEEP_OTHER_ORDER);
    keepkit_remove("c1-e1-a7.order");
    refused(test, BOXKEEP_OTHER_ORDER);
    keepkit_remove("c1-e1-a7.spec");
    refused(test, BOXKEEP_NO_SPEC);
    keepkit_put("c1-e1-a7.started", "torn", 4);
    refused(test, BOXKEEP_UNREADABLE);
    keepkit_remove("c1-e1-a7.started");
    refused(test, BOXKEEP_NOT_STARTED);
    CHECK_EQ_I64(test, boxkeep_settle(NULL, NULL, NULL), BOXKEEP_WRONG_CALL);
}

static void t_a_start_of_another_key_is_left_alone(ctest_t *test) {
    keepkit *kit = keeper_died(test);
    attemptfile_started started = {.key = keepkit_key, .boot = kit->boot};
    uint8_t bytes[ATTEMPTFILE_STARTED_BYTES];
    started.key.epoch++;
    CHECK(test, attemptfile_started_write(bytes, &started));
    keepkit_put("c1-e1-a7.started", bytes, sizeof bytes);
    refused(test, BOXKEEP_UNREADABLE);
}

static void t_an_order_without_clear_is_settled_at_once(ctest_t *test) {
    keepkit *kit = keeper_died(test);
    attemptfile_end end = {0};
    keepkit_clear(NULL);
    CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_turn(1), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && end.cause == ATTEMPTFILE_CAUSE_LOST);
    CHECK_EQ_U64(test, kit->box.clears, 0);
}

CTEST_SUITE("boxkeep_settle", {"settle_writes_one_end", t_settle_writes_one_end},
            {"settle_twice_changes_no_byte", t_settle_twice_changes_no_byte},
            {"a_box_that_appears_after_the_keeper_died_is_cleared", t_a_box_that_appears_after_the_keeper_died_is_cleared},
            {"settle_beside_a_living_keeper_does_nothing", t_settle_beside_a_living_keeper_does_nothing},
            {"settle_without_an_order_writes_nothing", t_settle_without_an_order_writes_nothing},
            {"a_start_of_another_key_is_left_alone", t_a_start_of_another_key_is_left_alone},
            {"an_order_without_clear_is_settled_at_once", t_an_order_without_clear_is_settled_at_once})
