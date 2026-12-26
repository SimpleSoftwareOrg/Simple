#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { NEW_MACHINE = 7, SEED = 77, MODEL = 1, ALL_THREE = 7, UNKNOWN_S = 60 };

static keyring_state before;

static uint32_t wake_s(void) {
    return keyring_bench_state()->run.wake_s;
}

static void t_a_restart_between_question_and_touch_keeps_the_public_part(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    char public_part[KEYRING_BENCH_PUBLIC];
    acts_accepted yes;
    keyring_bench_public(SEED, public_part);
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&wish, SEED));
    CHECK(test, keyring_bench_yes(&yes));
    CHECK(test, keyring_bench_start(2));
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 1);
    CHECK_EQ_MEM(test, keyring_bench_state()->waiting.rows[0].public_part, sizeof public_part, public_part, sizeof public_part);
    CHECK(test, keyring_bench_accept(&yes));
    CHECK(test, keyring_bench_start(3));
    CHECK_EQ_U64(test, wake_s(), 1);
    CHECK(test, keyring_bench_tick());
    CHECK(test, keyring_bench_opener(4) != NULL);
    CHECK_EQ_MEM(test, keyring_bench_opener(4)->public_part, sizeof public_part, public_part, sizeof public_part);
    CHECK_EQ_U64(test, keyring_bench_opener(4)->public_bytes, sizeof public_part);
    CHECK_EQ_U64(test, keyring_bench_opener(4)->person, KEYRING_BENCH_OWNER);
    CHECK(test, memcmp(keyring_bench_opener(4)->name, "robin", KEYRING_BENCH_NAME) == 0);
}

static void t_a_replay_gives_the_same_state(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK(test, keyring_bench_copy(5, 2));
    CHECK(test, keyring_bench_use(MODEL, 0, 1, 5));
    CHECK_EQ_U64(test, keyring_bench_take_out(3, KEYRING_STOLEN), ACTS_DONE);
    memcpy(&before, keyring_bench_state(), sizeof before);
    CHECK(test, evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    CHECK(test, memcmp(&before, keyring_bench_state(), sizeof before) == 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->stale, KEYRING_STOLEN);
}

static bool ask_for_two(acts_accepted *machine_yes, acts_accepted *paper_yes) {
    keyring_opener_asked first = keyring_bench_asking(KEYRING_MACHINE, 1, 0);
    keyring_opener_asked paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    return keyring_bench_open(true) && keyring_bench_ask(&first, 1) && keyring_bench_yes(machine_yes) &&
           keyring_bench_ask(&paper, 2) && keyring_bench_yes(paper_yes);
}

static uint32_t wake_after_tick(int64_t time_us) {
    keyring_bench_at(time_us);
    return keyring_bench_tick() ? wake_s() : UINT32_MAX;
}

static void t_a_yes_asks_for_the_next_second(ctest_t *test) {
    acts_accepted yes;
    acts_accepted paper_yes;
    CHECK(test, ask_for_two(&yes, &paper_yes));
    CHECK_EQ_U64(test, wake_s(), 0);
    CHECK(test, keyring_bench_accept(&yes));
    CHECK_EQ_U64(test, wake_s(), 1);
    CHECK(test, keyring_bench_accept(&paper_yes));
    CHECK(test, keyring_bench_accept(&yes));
    CHECK_EQ_U64(test, keyring_bench_state()->agreed.count, 2);
    CHECK_EQ_U64(test, wake_after_tick(INT64_MIN), UNKNOWN_S);
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 0);
    CHECK_EQ_U64(test, wake_after_tick(keyring_bench_t0), 1);
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 1);
    CHECK_EQ_U64(test, wake_after_tick(keyring_bench_t0), 0);
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 2);
}

static void t_the_probe_names_the_clock_and_its_wake(ctest_t *test) {
    CHECK_EQ_STR(test, keyring_clock_probe.selector, "keyring.run");
    CHECK_EQ_U64(test, keyring_clock_probe.wake_offset, offsetof(keyring_run, wake_s));
    CHECK_EQ_U64(test, keyring_clock_probe.need, keyring_need_view);
}

CTEST_SUITE("keyring_restart",
            {"a_restart_between_question_and_touch_keeps_the_public_part", t_a_restart_between_question_and_touch_keeps_the_public_part},
            {"a_replay_gives_the_same_state", t_a_replay_gives_the_same_state},
            {"a_yes_asks_for_the_next_second", t_a_yes_asks_for_the_next_second},
            {"the_probe_names_the_clock_and_its_wake", t_the_probe_names_the_clock_and_its_wake})
