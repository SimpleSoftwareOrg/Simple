#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum { ANNA = ACTS_BENCH_ANNA, CARA = ACTS_BENCH_CARA };

static uint64_t ask_for(uint8_t asking_part, uint64_t reference) {
    acts_asked event = acts_bench_question(ACTS_DELETE, asking_part, reference);
    return acts_bench_ask(&event);
}

static uint64_t one_open_act(void) {
    return acts_bench_open_with_people() ? ask_for(ACTS_PART_APPLICATION, 1) : 0u;
}

static void t_silence_ends_as_no(ctest_t *test) {
    int64_t end_us = acts_bench_t0 + acts_bench_week_us;
    uint64_t act = one_open_act();
    acts_agreed yes = acts_bench_yes(act, ANNA);
    CHECK(test, acts_bench_tick(end_us - 1));
    CHECK(test, acts_bench_row(act) != NULL);
    CHECK(test, acts_bench_tick(end_us));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_LATE);
    CHECK(test, acts_bench_row(act) == NULL);
    CHECK(test, acts_bench_agree_with(&yes, end_us + 1));
    CHECK(test, acts_bench_row(act) == NULL);
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_NO_SUCH_ACT);
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ACCEPTED), 0);
    act = ask_for(ACTS_PART_APPLICATION, 2);
    CHECK(test, acts_bench_agree(act, ANNA, end_us + 1));
    CHECK(test, acts_bench_count(ACTS_BENCH_ACCEPTED) == 0u && !acts_bench_agreed(act));
}

static void t_a_yes_at_the_end_comes_too_late(ctest_t *test) {
    int64_t end_us = acts_bench_t0 + acts_bench_week_us;
    uint64_t act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, end_us));
    CHECK(test, !acts_bench_agreed(act));
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_OVER);
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ACCEPTED), 0);
    CHECK(test, acts_bench_tick(end_us));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_LATE);
    act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, end_us - 1));
    CHECK(test, acts_bench_agreed(act));
}

static void t_a_yes_for_one_act_does_not_open_another(ctest_t *test) {
    acts_accepted heard;
    uint64_t first = one_open_act();
    uint64_t second = ask_for(ACTS_PART_APPLICATION, 2);
    CHECK(test, first != 0u && second != 0u && first != second);
    CHECK(test, acts_bench_agree(second, ANNA, acts_bench_t0));
    CHECK(test, acts_bench_agreed(second) && !acts_bench_agreed(first));
    CHECK(test, acts_bench_yes_heard(second, &heard) && heard.reference == 2u);
    CHECK(test, !acts_bench_yes_heard(first, &heard));
}

static void t_a_yes_works_once(ctest_t *test) {
    uint64_t act = one_open_act();
    acts_agreed yes = acts_bench_yes(act, ANNA);
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ACCEPTED), 1);
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ACCEPTED), 0);
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_AGREED_ALREADY);
    CHECK(test, acts_bench_end(act, ACTS_DONE, acts_bench_t0 + 1));
    CHECK(test, acts_bench_row(act) == NULL);
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0 + 2));
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_NO_SUCH_ACT);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_a_second_yes_does_not_make_the_first_last_longer(ctest_t *test) {
    uint64_t act = one_open_act();
    acts_agreed second = acts_bench_yes(act, CARA);
    second.key = 60;
    CHECK(test, acts_bench_add_key(60, CARA));
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0));
    CHECK(test, acts_bench_agree_with(&second, acts_bench_t0 + 5 * acts_bench_minute_us));
    CHECK_EQ_U64(test, acts_bench_row(act)->person, ANNA);
    CHECK_EQ_I64(test, acts_bench_row(act)->agreed_us, acts_bench_t0);
    CHECK_EQ_I64(test, acts_bench_row(act)->until_us, acts_bench_t0 + 10 * acts_bench_minute_us);
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_AGREED_ALREADY);
}

static void t_a_yes_ends_after_ten_minutes(ctest_t *test) {
    int64_t end_us = acts_bench_t0 + 10 * acts_bench_minute_us;
    acts_asked asked = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    acts_own_clock clock = {.accepted_seq = 1, .tick_seq = 2, .tick_time_us = acts_bench_t0};
    acts_accepted heard;
    uint64_t act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0) && acts_bench_yes_heard(act, &heard));
    CHECK_EQ_I64(test, acts_may_use(&asked, &heard, &clock), ACTS_USE_NOW);
    clock.tick_time_us = end_us - 1;
    CHECK_EQ_I64(test, acts_may_use(&asked, &heard, &clock), ACTS_USE_NOW);
    clock.tick_time_us = end_us;
    CHECK_EQ_I64(test, acts_may_use(&asked, &heard, &clock), ACTS_USE_TOO_LATE);
    CHECK(test, acts_bench_tick(end_us - 1));
    CHECK(test, acts_bench_agreed(act));
    CHECK(test, acts_bench_tick(end_us));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_LATE);
    CHECK(test, acts_bench_row(act) == NULL);
}

static void t_a_fault_without_its_guard_ends_like_every_other_act(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_FAULT_WITHOUT_GUARD, ACTS_PART_QUESTIONS, 1);
    uint64_t act;
    event.until_us = INT64_MAX;
    CHECK(test, acts_bench_open_with_people());
    act = acts_bench_ask(&event);
    CHECK_EQ_I64(test, acts_bench_row(act)->until_us, acts_bench_t0 + acts_bench_week_us);
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0) && acts_bench_agreed(act));
    CHECK_EQ_I64(test, acts_bench_row(act)->until_us, acts_bench_t0 + 10 * acts_bench_minute_us);
    event.reference = 2;
    event.until_us = acts_bench_t0 + 1;
    CHECK_EQ_I64(test, acts_bench_row(acts_bench_ask(&event))->until_us, acts_bench_t0 + 1);
}

static void t_a_yes_in_the_last_minute_has_its_ten_minutes(ctest_t *test) {
    int64_t yes_us = acts_bench_t0 + acts_bench_week_us - acts_bench_minute_us;
    uint64_t act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, yes_us));
    CHECK(test, acts_bench_tick(yes_us + 9 * acts_bench_minute_us));
    CHECK(test, acts_bench_agreed(act));
    CHECK(test, acts_bench_tick(yes_us + 10 * acts_bench_minute_us));
    CHECK(test, acts_bench_row(act) == NULL);
}

static void t_two_askers_with_the_same_reference_hear_only_their_own_answer(ctest_t *test) {
    int64_t end_us = acts_bench_t0 + acts_bench_week_us;
    acts_ended heard;
    acts_accepted accepted;
    uint64_t money = acts_bench_open_with_people() ? ask_for(ACTS_PART_MONEY, 7) : 0u;
    uint64_t keys = ask_for(ACTS_PART_KEYS, 7);
    acts_agreed yes = acts_bench_yes(keys, ANNA);
    yes.asking_part = ACTS_PART_KEYS;
    CHECK(test, acts_bench_agree_with(&yes, end_us - 1));
    CHECK(test, acts_bench_agreed(keys));
    CHECK(test, !acts_bench_agreed(money));
    CHECK(test, acts_bench_yes_heard(keys, &accepted) && !acts_bench_yes_heard(money, &accepted));
    CHECK(test, acts_bench_tick(end_us));
    CHECK_EQ_U64(test, acts_bench_said(keys), 0);
    CHECK(test, acts_bench_heard(money, &heard));
    CHECK_EQ_U64(test, heard.asking_part, ACTS_PART_MONEY);
    CHECK_EQ_U64(test, heard.reference, 7);
}

static void t_a_yes_for_another_asker_does_not_count(ctest_t *test) {
    uint64_t money = acts_bench_open_with_people() ? ask_for(ACTS_PART_MONEY, 7) : 0u;
    uint64_t keys = ask_for(ACTS_PART_KEYS, 7);
    acts_agreed yes = acts_bench_yes(money, ANNA);
    yes.asking_part = ACTS_PART_KEYS;
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK(test, acts_bench_row(money) != NULL);
    CHECK_EQ_U64(test, acts_bench_why(money), ACTS_WHY_OTHER_QUESTION);
    CHECK(test, !acts_bench_agreed(money));
    CHECK(test, !acts_bench_agreed(keys));
}

static void t_a_yes_with_another_reference_does_not_count(ctest_t *test) {
    uint64_t act = one_open_act();
    acts_agreed yes = acts_bench_yes(act, ANNA);
    yes.reference++;
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK(test, acts_bench_row(act) != NULL && !acts_bench_agreed(act));
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_OTHER_QUESTION);
    CHECK_EQ_U64(test, evtest_output_count(&acts_bench_kit()->bench), 1);
}

static void t_an_end_for_another_question_ends_nothing(ctest_t *test) {
    uint64_t act = one_open_act();
    acts_ended other = {.act = act, .reference = 2, .how = ACTS_WITHDRAWN, .asking_part = ACTS_PART_APPLICATION};
    CHECK(test, acts_bench_end_with(&other, acts_bench_t0) && acts_bench_row(act) != NULL);
    other = (acts_ended){.act = act, .reference = 1, .how = ACTS_WITHDRAWN, .asking_part = ACTS_PART_MONEY};
    CHECK(test, acts_bench_end_with(&other, acts_bench_t0) && acts_bench_row(act) != NULL);
    CHECK(test, acts_bench_end(act, ACTS_WITHDRAWN, acts_bench_t0) && acts_bench_row(act) == NULL);
}

static void t_a_yes_without_a_time_is_no(ctest_t *test) {
    uint64_t act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, INT64_MIN));
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_NO_TIME);
    CHECK(test, acts_bench_agree(act, ANNA, -1));
    CHECK_EQ_U64(test, acts_bench_why(act), ACTS_WHY_NO_TIME);
    CHECK(test, acts_bench_row(act) != NULL && !acts_bench_agreed(act));
}

static void t_a_yes_that_counts_says_all_that_the_asker_needs(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_MONEY_LIMIT, ACTS_PART_MONEY, 7);
    acts_accepted heard;
    uint64_t act;
    uint64_t note;
    event.whose = CARA;
    event.asker_class = ACTS_ASKER_AGENT;
    CHECK(test, acts_bench_open_with_people());
    act = acts_bench_ask(&event);
    note = evtest_next_seq(&acts_bench_kit()->bench);
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0) && acts_bench_yes_heard(act, &heard));
    CHECK_EQ_U64(test, heard.agreed, note);
    CHECK_EQ_U64(test, heard.key, acts_bench_key_of(ANNA));
    CHECK(test, memcmp(heard.subject_digest, event.subject_digest, sizeof heard.subject_digest) == 0);
    CHECK_EQ_I64(test, heard.until_us, acts_bench_t0 + 10 * acts_bench_minute_us);
    CHECK_EQ_U64(test, heard.reference, 7);
    CHECK_EQ_U64(test, heard.asker, event.asker);
    CHECK_EQ_U64(test, heard.whose, CARA);
    CHECK_EQ_U64(test, heard.person, ANNA);
    CHECK_EQ_U64(test, heard.kind, ACTS_MONEY_LIMIT);
    CHECK_EQ_U64(test, heard.asker_class, ACTS_ASKER_AGENT);
    CHECK_EQ_U64(test, heard.asking_part, ACTS_PART_MONEY);
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_NOT_COUNTED), 0);
}

static bool only_note(const acts_agreed *event) {
    static _Alignas(8) unsigned char bytes[256];
    uint32_t length = sizeof *event + ACTS_RANDOM_BYTES + ACTS_DEVICE_LEAST + 1u + ACTS_SIGNATURE_LEAST;
    evtest_event note = {.kind = ACTS_BENCH_AGREED, .len = length, .payload = bytes, .time_us = acts_bench_t0};
    memcpy(bytes, event, sizeof *event);
    return evtest_kit_fold(acts_bench_kit(), &note) == EVTEST_OK;
}

static void t_the_note_of_the_driver_alone_opens_nothing(ctest_t *test) {
    uint64_t act = one_open_act();
    acts_agreed yes = acts_bench_yes(act, ANNA);
    CHECK(test, only_note(&yes));
    CHECK(test, acts_bench_row(act) != NULL && !acts_bench_agreed(act));
    CHECK_EQ_I64(test, evtest_kit_start(acts_bench_kit(), 2, acts_bench_t0), EVTEST_OK);
    CHECK(test, acts_bench_row(act) != NULL && !acts_bench_agreed(act));
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK(test, acts_bench_count(ACTS_BENCH_ACCEPTED) == 1u && acts_bench_agreed(act));
}

static bool accept(uint64_t act, uint64_t reference, uint8_t asking_part, uint32_t person) {
    acts_accepted event = {.until_us = acts_bench_t0 + 5, .act = act, .reference = reference, .person = person,
                           .kind = ACTS_DELETE, .asker_class = ACTS_ASKER_PERSON, .asking_part = asking_part,
                           .agreed = 1, .key = 1};
    return acts_bench_step(ACTS_BENCH_ACCEPTED, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

static void t_an_accepted_yes_opens_its_own_act_once(ctest_t *test) {
    uint64_t act = one_open_act();
    CHECK(test, accept(act, 2, ACTS_PART_APPLICATION, ANNA) && !acts_bench_agreed(act));
    CHECK(test, accept(act, 1, ACTS_PART_MONEY, ANNA) && !acts_bench_agreed(act));
    CHECK(test, accept(act + 1u, 1, ACTS_PART_APPLICATION, ANNA) && !acts_bench_agreed(act));
    CHECK(test, accept(act, 1, ACTS_PART_APPLICATION, ANNA) && acts_bench_agreed(act));
    CHECK_EQ_I64(test, acts_bench_row(act)->until_us, acts_bench_t0 + 5);
    CHECK(test, accept(act, 1, ACTS_PART_APPLICATION, CARA));
    CHECK_EQ_U64(test, acts_bench_row(act)->person, ANNA);
}

static void t_a_yes_that_counted_stays_when_the_person_is_removed_afterwards(ctest_t *test) {
    uint64_t act = one_open_act();
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0));
    CHECK(test, acts_bench_remove_person(ANNA));
    CHECK_EQ_U64(test, acts_bench_said(act), 0);
    CHECK(test, acts_bench_tick(acts_bench_t0 + 10 * acts_bench_minute_us - 1));
    CHECK_EQ_U64(test, acts_bench_said(act), 0);
    CHECK(test, acts_bench_row(act) != NULL && acts_bench_row(act)->person == ANNA);
}

CTEST_SUITE("acts_yes", {"silence_ends_as_no", t_silence_ends_as_no},
            {"a_yes_at_the_end_comes_too_late", t_a_yes_at_the_end_comes_too_late},
            {"a_yes_for_one_act_does_not_open_another", t_a_yes_for_one_act_does_not_open_another},
            {"a_yes_works_once", t_a_yes_works_once},
            {"a_second_yes_does_not_make_the_first_last_longer", t_a_second_yes_does_not_make_the_first_last_longer},
            {"a_yes_ends_after_ten_minutes", t_a_yes_ends_after_ten_minutes},
            {"a_fault_without_its_guard_ends_like_every_other_act", t_a_fault_without_its_guard_ends_like_every_other_act},
            {"a_yes_in_the_last_minute_has_its_ten_minutes", t_a_yes_in_the_last_minute_has_its_ten_minutes},
            {"two_askers_with_the_same_reference_hear_only_their_own_answer",
             t_two_askers_with_the_same_reference_hear_only_their_own_answer},
            {"a_yes_for_another_asker_does_not_count", t_a_yes_for_another_asker_does_not_count},
            {"a_yes_with_another_reference_does_not_count", t_a_yes_with_another_reference_does_not_count},
            {"an_end_for_another_question_ends_nothing", t_an_end_for_another_question_ends_nothing},
            {"a_yes_without_a_time_is_no", t_a_yes_without_a_time_is_no},
            {"a_yes_that_counts_says_all_that_the_asker_needs", t_a_yes_that_counts_says_all_that_the_asker_needs},
            {"the_note_of_the_driver_alone_opens_nothing", t_the_note_of_the_driver_alone_opens_nothing},
            {"an_accepted_yes_opens_its_own_act_once", t_an_accepted_yes_opens_its_own_act_once},
            {"a_yes_that_counted_stays_when_the_person_is_removed_afterwards",
             t_a_yes_that_counted_stays_when_the_person_is_removed_afterwards})
