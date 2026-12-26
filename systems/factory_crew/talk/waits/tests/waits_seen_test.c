#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static crew_wait_asked wait_for(uint64_t key, uint64_t about, uint8_t what) {
    return (crew_wait_asked){.run = 1, .key = key, .about = about, .warm_s = 300, .what = what};
}

static void ask_silent(ctest_t *test, uint64_t key, uint64_t about, uint8_t what) {
    crew_wait_asked asked = wait_for(key, about, what);
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
}

static void ask_ends(ctest_t *test, crew_wait_asked asked, uint64_t result) {
    crew_wait_over over = {0};
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.key, asked.key);
    CHECK_EQ_U64(test, over.why, CREW_WAIT_HAPPENED);
    CHECK_EQ_U64(test, over.result, result);
}

static void t_given_after_the_end_is_not_new(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    ask_silent(test, 1, 0, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_say(2, 0, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_give(seq, 1));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    ask_silent(test, 2, 0, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_give(seq, 1));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_given_before_the_first_wait_is_not_new(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked other = {.run = 3, .key = 1, .what = CREW_WAIT_FOR_MESSAGE};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 42, &seq));
    CHECK(test, waits_bench_give(seq, 1));
    ask_silent(test, 1, 0, CREW_WAIT_FOR_MESSAGE);
    ask_silent(test, 2, 42, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_ask(&other));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_given_answer_is_not_new_for_any(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(41, &seq));
    CHECK(test, waits_bench_give(seq, 1));
    ask_silent(test, 1, 0, CREW_WAIT_FOR_ANSWER);
    ask_ends(test, wait_for(2, 41, CREW_WAIT_FOR_ANSWER), seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_named_message_ends_one_later_wait(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 42, &first));
    ask_ends(test, wait_for(1, 42, CREW_WAIT_FOR_MESSAGE), first);
    ask_silent(test, 2, 42, CREW_WAIT_FOR_MESSAGE);
    ask_silent(test, 3, first, CREW_WAIT_FOR_MESSAGE);
    ask_silent(test, 4, 0, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_say(2, 42, &second));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 2);
    CHECK(test, waits_find_slot(waits_bench_book(), 1, 3) != NULL);
    ask_silent(test, 5, 0, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_folds_again());
}

static void t_message_is_found_by_its_number(ctest_t *test) {
    uint64_t other = 0;
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 42, &other));
    CHECK(test, waits_bench_say(2, 43, &seq));
    ask_ends(test, wait_for(1, seq, CREW_WAIT_FOR_MESSAGE), seq);
    ask_silent(test, 2, seq, CREW_WAIT_FOR_MESSAGE);
    ask_ends(test, wait_for(3, 0, CREW_WAIT_FOR_MESSAGE), other);
    CHECK(test, waits_bench_folds_again());
}

static void t_named_answer_stays_there(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(42, &seq));
    ask_ends(test, wait_for(1, 42, CREW_WAIT_FOR_ANSWER), seq);
    ask_ends(test, wait_for(2, 42, CREW_WAIT_FOR_ANSWER), seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_older_answer_is_not_lost(ctest_t *test) {
    uint64_t older = 0;
    uint64_t newer = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(41, &older));
    CHECK(test, waits_bench_answer(42, &newer));
    ask_ends(test, wait_for(1, 42, CREW_WAIT_FOR_ANSWER), newer);
    ask_ends(test, wait_for(2, 0, CREW_WAIT_FOR_ANSWER), older);
    ask_silent(test, 3, 0, CREW_WAIT_FOR_ANSWER);
    CHECK(test, waits_bench_folds_again());
}

static void t_older_message_is_not_lost(ctest_t *test) {
    uint64_t older = 0;
    uint64_t newer = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 41, &older));
    CHECK(test, waits_bench_say(2, 42, &newer));
    CHECK(test, waits_bench_give(newer, 1));
    ask_ends(test, wait_for(1, 0, CREW_WAIT_FOR_MESSAGE), older);
    ask_silent(test, 2, 0, CREW_WAIT_FOR_MESSAGE);
    CHECK(test, waits_bench_folds_again());
}

static void t_new_event_in_an_old_place_is_new(ctest_t *test) {
    uint64_t first = 0;
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 42, &first));
    ask_ends(test, wait_for(1, 42, CREW_WAIT_FOR_MESSAGE), first);
    for (uint32_t count = 1; count < WAITS_HAPPENED; count++) CHECK(test, waits_bench_answer(7, &seq));
    ask_silent(test, 2, 42, CREW_WAIT_FOR_MESSAGE);
    waits_bench_pass(270);
    CHECK(test, waits_bench_tick(270));
    CHECK(test, waits_bench_say(2, 42, &seq));
    ask_ends(test, wait_for(3, 42, CREW_WAIT_FOR_MESSAGE), seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_given_finds_no_free_run(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(2, 0, &seq));
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked asked = {.run = run, .key = 1, .about = run, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
    }
    CHECK(test, waits_bench_give(seq, WAITS_RUNS + 1));
    CHECK(test, waits_find_run(waits_bench_book(), WAITS_RUNS + 1) == NULL);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_runs, 0);
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_seen",
            {"given_after_the_end_is_not_new", t_given_after_the_end_is_not_new},
            {"given_before_the_first_wait_is_not_new", t_given_before_the_first_wait_is_not_new},
            {"given_answer_is_not_new_for_any", t_given_answer_is_not_new_for_any},
            {"named_message_ends_one_later_wait", t_named_message_ends_one_later_wait},
            {"message_is_found_by_its_number", t_message_is_found_by_its_number},
            {"named_answer_stays_there", t_named_answer_stays_there},
            {"older_answer_is_not_lost", t_older_answer_is_not_lost},
            {"older_message_is_not_lost", t_older_message_is_not_lost},
            {"new_event_in_an_old_place_is_new", t_new_event_in_an_old_place_is_new},
            {"given_finds_no_free_run", t_given_finds_no_free_run})
