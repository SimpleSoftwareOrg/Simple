#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keystore/tests/kit.h"

static bool picture_is(keystore_state state, keystore_held one, keystore_held two, keystore_held three) {
    const kit_picture *last = keystore_kit_last();
    return last->state == state && last->held[0] == one && last->held[4] == two && last->held[31] == three;
}

static uint32_t others_known(void) {
    uint32_t known = 0;
    for (uint32_t index = 0; index < KEYSTORE_KEYS; index++) {
        if (index != 0 && index != 4 && index != 31 && (keystore_kit_last()->held[index] != 0 || keystore_kit_last()->version[index] != 0)) known++;
    }
    return known;
}

static void t_after_the_start_the_picture_is_told_once(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    CHECK_EQ_I64(test, keystore_state_of(&kit_keystore), KEYSTORE_NOT_KNOWN);
    kit_run_ms(60000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
    CHECK_EQ_U64(test, keystore_kit_last()->version[4], 3);
    CHECK_EQ_U64(test, others_known(), 0);
    CHECK_EQ_I64(test, keystore_kit_last()->at_utc, 1800000000);
    CHECK_EQ_I64(test, keystore_state_of(&kit_keystore), KEYSTORE_IS_OPEN);
}

static void t_a_value_is_read_once_for_each_version(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(3600000);
    CHECK_EQ_U64(test, kit_made.asked[MADE_VALUE], 3);
    kit_made.entries[KIT_KEY_ONE].version = 2;
    kit_run_ms(60000);
    CHECK_EQ_U64(test, kit_made.asked[MADE_VALUE], 4);
    CHECK_EQ_U64(test, kit_folded.count, 2);
    CHECK_EQ_U64(test, keystore_kit_last()->version[0], 2);
}

static void t_a_lock_and_an_unlock_are_told(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.sealed = true;
    kit_run_ms(KEYSTORE_OPEN_EVERY_MS);
    CHECK_EQ_U64(test, kit_folded.count, 2);
    CHECK(test, picture_is(KEYSTORE_IS_LOCKED, KEYSTORE_KEY_NOT_KNOWN, KEYSTORE_KEY_NOT_KNOWN, KEYSTORE_KEY_NOT_KNOWN));
    CHECK_EQ_U64(test, keystore_kit_last()->version[4], 0);
    kit_run_ms(3600000);
    CHECK_EQ_U64(test, kit_folded.count, 2);
    kit_made.sealed = false;
    kit_run_ms(KEYSTORE_SHUT_EVERY_MS + 100);
    CHECK_EQ_U64(test, kit_folded.count, 3);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
}

static void t_a_locked_store_is_asked_for_its_lock_only(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.sealed = true;
    kit_run_ms(600000);
    CHECK(test, kit_made.asked[MADE_SEAL] > 100);
    CHECK_EQ_U64(test, kit_made.asked[MADE_LOGIN] + kit_made.asked[MADE_VERSION] + kit_made.asked[MADE_VALUE], 0);
}

static void t_a_key_that_is_added_is_seen_within_40_seconds(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(600000);
    kit_made.entries[KIT_KEY_THREE] = (made_entry){.path = "made-up-long", .value = "made-up-long-key-0123456789", .version = 2, .there = true};
    kit_run_ms(40000);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE));
    uint32_t versions = kit_made.asked[MADE_VERSION];
    kit_run_ms(200000);
    CHECK_EQ_U64(test, kit_made.asked[MADE_VERSION], versions);
}

static void t_a_deleted_newest_version_is_missing(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.entries[KIT_KEY_TWO].deleted = true;
    kit_run_ms(1000);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING, KEYSTORE_KEY_MISSING));
}

static void t_a_key_of_the_wrong_form_is_unusable(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.entries[KIT_KEY_ONE].value = "not a bot token";
    kit_made.entries[KIT_KEY_TWO].refused = true;
    kit_run_ms(1000);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_UNUSABLE, KEYSTORE_KEY_REFUSED, KEYSTORE_KEY_MISSING));
}

static void t_a_persons_notes_change_nothing_and_are_not_told(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.notes = true;
    kit_run_ms(1000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
    CHECK_EQ_U64(test, keystore_kit_last()->version[0], 1);
    CHECK(test, !kit_logged("nnnnnnnn"));
}

static void t_one_bad_look_is_no_news(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.down = true;
    while (!kit_keystore.clockwork.silent) kit_run_ms(100);
    kit_made.down = false;
    kit_run_ms(60000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
}

static void t_a_store_that_stays_away_is_told_once(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.down = true;
    kit_run_ms(15000);
    CHECK_EQ_U64(test, kit_folded.count, 2);
    CHECK(test, picture_is(KEYSTORE_IS_AWAY, KEYSTORE_KEY_NOT_KNOWN, KEYSTORE_KEY_NOT_KNOWN, KEYSTORE_KEY_NOT_KNOWN));
    kit_run_ms(600000);
    CHECK_EQ_U64(test, kit_folded.count, 2);
}

static void t_a_refused_sign_in_is_its_own_state(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.refuses_login = true;
    kit_run_ms(1000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
    CHECK_EQ_U64(test, keystore_kit_last()->state, KEYSTORE_REFUSES_US);
}

static void fetch_and_expect_news(ctest_t *test, keystore_rc wanted) {
    uint32_t before = kit_folded.count;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), wanted);
    kit_made.sealed = false;
    kit_made.fault = MADE_WELL;
    kit_run_ms(3000);
    CHECK_EQ_U64(test, kit_folded.count, before + 1u);
    CHECK_EQ_U64(test, keystore_kit_last()->state, KEYSTORE_IS_OPEN);
}

static void t_whoever_got_no_key_hears_of_the_store_again(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.sealed = true;
    fetch_and_expect_news(test, KEYSTORE_LOCKED);
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    fetch_and_expect_news(test, KEYSTORE_UNREACHABLE);
    kit_made.fault = MADE_NOT_JSON;
    fetch_and_expect_news(test, KEYSTORE_BAD_ANSWER);
    kit_run_ms(60000);
    CHECK_EQ_U64(test, kit_folded.count, 4);
}

static void t_a_good_fetch_is_no_news(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_OK);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_LONG", "two.example"), KEYSTORE_ABSENT);
    kit_run_ms(60000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
}

static uint32_t most_steps_in_a_turn(uint32_t turns) {
    uint32_t most = 0;
    for (uint32_t round = 0; round < turns; round++) {
        uint32_t before = kit_made.steps;
        keystore_kit_turn();
        if (kit_made.steps - before > most) most = kit_made.steps - before;
        simclock_advance(&kit_clock, 1);
    }
    return most;
}

static void t_a_look_never_waits_in_a_turn(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.fault_at = MADE_SEAL;
    kit_made.fault = MADE_SILENT;
    for (uint32_t round = 0; round < 50; round++) {
        uint64_t before = keystore_kit_config().mono.ops->now_ms(&kit_clock);
        keystore_kit_turn();
        CHECK_EQ_U64(test, keystore_kit_config().mono.ops->now_ms(&kit_clock), before);
        simclock_advance(&kit_clock, 100);
    }
    CHECK(test, kit_made.asked[MADE_SEAL] <= 2);
}

static void t_a_turn_has_an_end_whatever_the_store_sends(ctest_t *test) {
    static const made_fault faults[] = {MADE_TRICKLES, MADE_TOO_LONG, MADE_WELL};
    for (size_t index = 0; index < MADE_KINDS * sizeof faults / sizeof faults[0]; index++) {
        CHECK(test, keystore_kit_start());
        kit_made.fault_at = (made_kind)(index % MADE_KINDS);
        kit_made.fault = faults[index / MADE_KINDS];
        if (kit_made.fault == MADE_WELL) kit_made.piece = 1;
        CHECK(test, most_steps_in_a_turn(300) <= KEYSTORE_TURN_STEPS);
        CHECK(test, kit_made.steps > KEYSTORE_TURN_STEPS);
    }
}

static void t_a_long_answer_is_read_over_many_turns(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.notes = true;
    kit_made.piece = 512;
    kit_run_ms(3000);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
}

static uint64_t away_after_ms(uint32_t every_ms) {
    ports_clock_t clock = keystore_kit_config().mono;
    uint64_t began = clock.ops->now_ms(clock.ctx);
    uint64_t next = began;
    while (next < began + 60000 && keystore_state_of(&kit_keystore) != KEYSTORE_IS_AWAY) {
        uint64_t now = clock.ops->now_ms(clock.ctx);
        if (now < next) kit_run_ms(next - now);
        (void)kit_fetch("MADE_UP_BOT", "one.example");
        next += every_ms;
        keystore_kit_turn();
    }
    return clock.ops->now_ms(clock.ctx) - began;
}

static void t_away_is_told_also_while_requests_come(ctest_t *test) {
    static const uint32_t every[] = {20, 1000, 2000, 3000, 6000};
    for (size_t index = 0; index < sizeof every / sizeof every[0]; index++) {
        CHECK(test, keystore_kit_start());
        kit_run_ms(1000);
        kit_made.fault_at = MADE_LOGIN;
        kit_made.fault = MADE_SILENT;
        uint64_t passed = away_after_ms(every[index]);
        CHECK(test, passed >= KEYSTORE_AWAY_MS && passed <= 15000);
        kit_run_ms(100);
        CHECK_EQ_U64(test, keystore_kit_last()->state, KEYSTORE_IS_AWAY);
        kit_made.fault = MADE_WELL;
        kit_run_ms(12000);
        CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
    }
}

static void t_away_is_told_when_the_request_comes_before_every_turn(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    for (uint32_t round = 0; round < 1000; round++) {
        (void)kit_fetch("MADE_UP_BOT", "one.example");
        keystore_kit_turn();
        simclock_advance(&kit_clock, 20);
    }
    CHECK_EQ_U64(test, keystore_kit_last()->state, KEYSTORE_IS_AWAY);
    CHECK(test, kit_folded.count <= 5);
}

static void t_whoever_was_not_even_asked_for_hears_of_the_store_again(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.slow_ms = 490;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_OK);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_OK);
    kit_made.slow_ms = 0;
    kit_run_ms(1);
    CHECK_EQ_U64(test, kit_folded.count, 1);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_UNREACHABLE);
    kit_run_ms(3000);
    CHECK_EQ_U64(test, kit_folded.count, 2);
    CHECK_EQ_U64(test, keystore_kit_last()->state, KEYSTORE_IS_OPEN);
}

static void t_one_bad_fetch_is_not_away(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_UNREACHABLE);
    kit_made.fault = MADE_WELL;
    kit_run_ms(20000);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_OK);
    kit_made.fault = MADE_NOT_JSON;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_BAD_ANSWER);
    kit_run_ms(10);
    CHECK_EQ_I64(test, keystore_state_of(&kit_keystore), KEYSTORE_IS_OPEN);
}

static void t_a_fetch_that_asks_nobody_leaves_the_look_alone(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_run_ms(1000);
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_UNREACHABLE);
    kit_made.fault = MADE_WELL;
    kit_made.naps = 1;
    simclock_advance(&kit_clock, KEYSTORE_SOON_MS);
    while (kit_keystore.job.stage != KEYSTORE_ASK_VERSION || kit_keystore.job.row != 1) keystore_kit_turn();
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_UNREACHABLE);
    kit_run_ms(500);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
}

static void t_without_a_store_nothing_runs(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    memset(&kit_keystore, 0, sizeof kit_keystore);
    drv port = keystore_driver(&kit_keystore);
    for (uint32_t round = 0; round < 10; round++) {
        keystore_kit_turn();
        simclock_advance(&kit_clock, 60000);
    }
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    CHECK(test, !port.busy(port.self));
    CHECK(test, !keystore_serves(&kit_keystore, core_str_from_cstr("MADE_UP_BOT")));
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_ABSENT);
    CHECK_EQ_I64(test, keystore_state_of(&kit_keystore), KEYSTORE_NOT_KNOWN);
    CHECK_EQ_U64(test, kit_made.asked[MADE_SEAL] + kit_made.asked[MADE_LOGIN], 0);
    CHECK_EQ_U64(test, kit_folded.count, 0);
}

static void t_a_fetch_in_the_middle_of_a_look_gets_its_key(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.naps = 1;
    while (kit_keystore.job.stage != KEYSTORE_ASK_VERSION) keystore_kit_turn();
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_OK);
    kit_run_ms(2000);
    CHECK_EQ_U64(test, kit_folded.count, 1);
    CHECK(test, picture_is(KEYSTORE_IS_OPEN, KEYSTORE_KEY_THERE, KEYSTORE_KEY_THERE, KEYSTORE_KEY_MISSING));
}

CTEST_SUITE("keystore_look",
            {"after_the_start_the_picture_is_told_once", t_after_the_start_the_picture_is_told_once},
            {"a_value_is_read_once_for_each_version", t_a_value_is_read_once_for_each_version},
            {"a_lock_and_an_unlock_are_told", t_a_lock_and_an_unlock_are_told},
            {"a_locked_store_is_asked_for_its_lock_only", t_a_locked_store_is_asked_for_its_lock_only},
            {"a_key_that_is_added_is_seen_within_40_seconds", t_a_key_that_is_added_is_seen_within_40_seconds},
            {"a_deleted_newest_version_is_missing", t_a_deleted_newest_version_is_missing},
            {"a_key_of_the_wrong_form_is_unusable", t_a_key_of_the_wrong_form_is_unusable},
            {"a_persons_notes_change_nothing_and_are_not_told", t_a_persons_notes_change_nothing_and_are_not_told},
            {"one_bad_look_is_no_news", t_one_bad_look_is_no_news},
            {"a_store_that_stays_away_is_told_once", t_a_store_that_stays_away_is_told_once},
            {"a_refused_sign_in_is_its_own_state", t_a_refused_sign_in_is_its_own_state},
            {"whoever_got_no_key_hears_of_the_store_again", t_whoever_got_no_key_hears_of_the_store_again},
            {"a_good_fetch_is_no_news", t_a_good_fetch_is_no_news},
            {"a_look_never_waits_in_a_turn", t_a_look_never_waits_in_a_turn},
            {"without_a_store_nothing_runs", t_without_a_store_nothing_runs},
            {"a_fetch_in_the_middle_of_a_look_gets_its_key", t_a_fetch_in_the_middle_of_a_look_gets_its_key},
            {"a_turn_has_an_end_whatever_the_store_sends", t_a_turn_has_an_end_whatever_the_store_sends},
            {"a_long_answer_is_read_over_many_turns", t_a_long_answer_is_read_over_many_turns},
            {"away_is_told_also_while_requests_come", t_away_is_told_also_while_requests_come},
            {"one_bad_fetch_is_not_away", t_one_bad_fetch_is_not_away},
            {"a_fetch_that_asks_nobody_leaves_the_look_alone", t_a_fetch_that_asks_nobody_leaves_the_look_alone},
            {"away_is_told_when_the_request_comes_before_every_turn", t_away_is_told_when_the_request_comes_before_every_turn},
            {"whoever_was_not_even_asked_for_hears_of_the_store_again", t_whoever_was_not_even_asked_for_hears_of_the_store_again})
