#include <string.h>

#include "apps/factory/starter/src/starter_parts.h"
#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

static starterkit *const kit = &starterkit_bench;

static const char deaf[] = "#!/bin/sh\ntrap '' TERM\necho deaf >>\"$1/starts\"\n[ -e \"$1/slow\" ] || echo ready >&3\n"
                           "while :; do sleep 0.05; done\n";

static bool order_now(const char *order) {
    core_buf_t answer;
    (void)core_buf_init(&answer, kit->text, sizeof kit->text);
    starter_order_do(&kit->machine, core_str_from_cstr(order), &answer);
    return core_str_starts_with(core_buf_str(&answer), core_str_from_cstr("done"));
}

static bool order_new(void) {
    char order[STARTER_ORDER_BYTES] = "take ";
    verbook_digest digest;
    core_buf_t into;
    if (!starterkit_put(kit, "app", "#!/bin/sh\necho new >>\"$1/starts\"\necho ready >&3\nexec sleep 60\n", &digest)) return false;
    (void)core_buf_init(&into, order + 5, sizeof order - 5);
    starter_hex_put(&into, &digest);
    return order_now(order);
}

static bool three(void) {
    return starterkit_begin(kit) && starterkit_good(kit, "one") && starterkit_good(kit, "two") && starterkit_good(kit, "three");
}

static bool nobody_is_blamed(void) {
    return kit->machine.note.backs == 0 && starterkit_count(kit, "app/journal", " back done 0 ") == 0;
}

static bool two_and_a_slow_one(void) {
    return starterkit_begin(kit) && starterkit_good(kit, "one") && starterkit_good(kit, "two") && starterkit_write(kit, "slow", "") &&
           starterkit_take(kit, deaf);
}

static void t_a_going_back_ordered_while_a_late_one_ends(ctest_t *test) {
    CHECK(test, two_and_a_slow_one());
    kit->setup.times.ready_ms = 1000;
    kit->setup.times.end_ms = 1500;
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_ENDING, STARTER_RUNS));
    CHECK(test, kit->machine.note.why == STARTER_WHY_LATE && order_now("back"));
    kit->machine.setup.times.ready_ms = STARTERKIT_LONG_MS;
    CHECK(test, starterkit_ready(kit) && nobody_is_blamed());
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "deaf\ntwo\n");
    starterkit_end(kit);
}

static void t_a_crash_directly_after_an_order(ctest_t *test) {
    CHECK(test, three() && starterkit_runs(kit));
    CHECK(test, starterkit_end_process(kit->machine.note.process) && order_now("back"));
    CHECK(test, starterkit_until_starts(kit, "three\ntwo\n") && starterkit_ready(kit) && nobody_is_blamed());
    starterkit_end(kit);
}

static void t_a_crash_after_an_order_there_and_back(ctest_t *test) {
    CHECK(test, three() && starterkit_runs(kit));
    CHECK(test, starterkit_end_process(kit->machine.note.process) && order_new() && order_now("back"));
    CHECK(test, starterkit_until_starts(kit, "three\nthree\n") && starterkit_ready(kit) && nobody_is_blamed());
    starterkit_end(kit);
}

static void t_an_order_does_not_stop_the_end_a_person_wants(ctest_t *test) {
    CHECK(test, three() && starterkit_runs(kit));
    starter_end_program(&kit->machine);
    CHECK(test, order_now("back") && starterkit_until(kit, STARTER_DONE, STARTER_IDLE));
    starter_close(&kit->machine);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "three\n");
    starterkit_end(kit);
}

static bool dies_while_late(void) {
    int32_t child;
    if (!starterkit_begin(kit) || !starterkit_good(kit, "old") || !starterkit_write(kit, "slow", "")) return false;
    if (!starterkit_take(kit, deaf)) return false;
    kit->setup.times.ready_ms = 500;
    kit->setup.times.end_ms = STARTERKIT_LONG_MS;
    child = starterkit_apart(kit, NULL);
    kit->setup.times.ready_ms = STARTERKIT_LONG_MS;
    return starterkit_wait_noted(kit, STARTER_RUNS, STARTER_WHY_LATE) && starterkit_kill(child);
}

static void t_a_late_one_is_left_by_the_next_starter_at_the_same_time(ctest_t *test) {
    CHECK(test, dies_while_late() && starterkit_alive(kit->noted.process));
    CHECK(test, kit->noted.ends_ms > STARTERKIT_LONG_MS);
    kit->noted.ends_ms -= STARTERKIT_LONG_MS;
    CHECK(test, starterkit_note_write(kit) && starterkit_open(kit));
    CHECK(test, starterkit_until_starts(kit, "deaf\nold\n") && !starterkit_alive(kit->noted.process));
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " it did not get ready in time\n"), 1);
    starterkit_end(kit);
}

static void t_the_next_starter_does_not_kill_before_the_time(ctest_t *test) {
    CHECK(test, dies_while_late() && starterkit_open(kit));
    starterkit_turns(kit, 500);
    CHECK(test, kit->machine.state == STARTER_ENDING && kit->machine.note.ends_ms == kit->noted.ends_ms);
    CHECK(test, starterkit_alive(kit->noted.process));
    kit->machine.setup.times.end_ms = 100;
    starterkit_end(kit);
    CHECK(test, !starterkit_alive(kit->noted.process));
}

static void t_a_late_one_that_ended_unseen_is_left(ctest_t *test) {
    CHECK(test, dies_while_late() && starterkit_end_process(kit->noted.process));
    memcpy(kit->noted.boot, "another", sizeof "another");
    CHECK(test, starterkit_note_write(kit) && starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "deaf\nold\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " it did not get ready in time\n"), 1);
    starterkit_end(kit);
}

static bool dies_after_an_order(void) {
    int32_t child;
    if (!starterkit_begin(kit) || !starterkit_good(kit, "old") || !starterkit_take(kit, deaf)) return false;
    kit->setup.times.end_ms = STARTERKIT_LONG_MS;
    child = starterkit_apart(kit, NULL);
    if (!starterkit_wait_noted(kit, STARTER_READY, STARTER_WHY_NOT) || !starterkit_good(kit, "new")) return false;
    kit->setup.times.end_ms = 200;
    return starterkit_wait_noted(kit, STARTER_READY, STARTER_WHY_OTHER) && starterkit_kill(child);
}

static void t_an_ordered_change_goes_on_with_the_next_starter(ctest_t *test) {
    CHECK(test, dies_after_an_order() && starterkit_open(kit));
    CHECK(test, starterkit_until_starts(kit, "deaf\nnew\n") && starterkit_ready(kit) && nobody_is_blamed());
    CHECK(test, !starterkit_alive(kit->noted.process));
    starterkit_end(kit);
}

static void t_an_order_there_and_back_ends_the_old_run_too(ctest_t *test) {
    CHECK(test, dies_after_an_order() && starterkit_order(kit, "back") && starterkit_open(kit));
    CHECK(test, starterkit_until_starts(kit, "deaf\ndeaf\n") && starterkit_ready(kit) && nobody_is_blamed());
    CHECK(test, !starterkit_alive(kit->noted.process));
    starterkit_end(kit);
}

static bool dies_while_a_person_ends_it(void) {
    if (!three() || starterkit_dies(kit) == 0) return false;
    kit->noted.why = STARTER_WHY_PERSON;
    kit->noted.ends_ms = kit->noted.begun_ms;
    return starterkit_note_write(kit) && starterkit_alive(kit->noted.process);
}

static void t_the_end_a_person_wants_goes_on_with_the_next_starter(ctest_t *test) {
    CHECK(test, dies_while_a_person_ends_it() && starterkit_open(kit));
    CHECK(test, starterkit_until(kit, STARTER_DONE, STARTER_IDLE) && !starterkit_alive(kit->noted.process));
    starter_close(&kit->machine);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "three\n");
    starterkit_end(kit);
}

static void t_an_end_asked_for_before_the_first_look_ends_what_runs(ctest_t *test) {
    CHECK(test, three() && starterkit_dies(kit) > 0 && starterkit_open(kit));
    CHECK(test, starterkit_stop(kit) && !starterkit_alive(kit->noted.process));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "three\n");
    starterkit_end(kit);
}

static void t_an_order_without_a_starter_is_newer_than_the_end_a_person_wanted(ctest_t *test) {
    CHECK(test, dies_while_a_person_ends_it() && starterkit_order(kit, "back") && starterkit_open(kit));
    CHECK(test, starterkit_until_starts(kit, "three\ntwo\n") && starterkit_ready(kit));
    starterkit_end(kit);
}

static bool dies_after_ending_was_said(void) {
    int32_t child;
    if (!starterkit_begin(kit) || !starterkit_good(kit, "old")) return false;
    if (!starterkit_take(kit, "#!/bin/sh\necho self >>\"$1/starts\"\necho ending >&3\n"
                                     "while [ ! -e \"$1/go\" ]; do sleep 0.02; done\nexit 3\n")) return false;
    child = starterkit_apart(kit, NULL);
    return starterkit_wait_noted(kit, STARTER_RUNS, STARTER_WHY_PROGRAM) && starterkit_kill(child);
}

static void t_a_program_that_said_ending_may_take_its_time(ctest_t *test) {
    CHECK(test, dies_after_ending_was_said());
    kit->setup.times.ready_ms = 1;
    CHECK(test, starterkit_open(kit));
    starterkit_turns(kit, 300);
    CHECK(test, kit->machine.state == STARTER_LIVE && starterkit_alive(kit->noted.process));
    CHECK(test, starterkit_write(kit, "go", "") && starterkit_until(kit, STARTER_DONE, STARTER_IDLE));
    starter_close(&kit->machine);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "self\n");
    starterkit_end(kit);
}

CTEST_SUITE("starter_end",
            {"a_going_back_ordered_while_a_late_one_ends", t_a_going_back_ordered_while_a_late_one_ends},
            {"a_crash_directly_after_an_order", t_a_crash_directly_after_an_order},
            {"a_crash_after_an_order_there_and_back", t_a_crash_after_an_order_there_and_back},
            {"an_order_does_not_stop_the_end_a_person_wants", t_an_order_does_not_stop_the_end_a_person_wants},
            {"a_late_one_is_left_by_the_next_starter_at_the_same_time", t_a_late_one_is_left_by_the_next_starter_at_the_same_time},
            {"the_next_starter_does_not_kill_before_the_time", t_the_next_starter_does_not_kill_before_the_time},
            {"a_late_one_that_ended_unseen_is_left", t_a_late_one_that_ended_unseen_is_left},
            {"an_ordered_change_goes_on_with_the_next_starter", t_an_ordered_change_goes_on_with_the_next_starter},
            {"an_order_there_and_back_ends_the_old_run_too", t_an_order_there_and_back_ends_the_old_run_too},
            {"the_end_a_person_wants_goes_on_with_the_next_starter", t_the_end_a_person_wants_goes_on_with_the_next_starter},
            {"an_end_asked_for_before_the_first_look_ends_what_runs", t_an_end_asked_for_before_the_first_look_ends_what_runs},
            {"an_order_without_a_starter_is_newer_than_the_end_a_person_wanted", t_an_order_without_a_starter_is_newer_than_the_end_a_person_wanted},
            {"a_program_that_said_ending_may_take_its_time", t_a_program_that_said_ending_may_take_its_time})
