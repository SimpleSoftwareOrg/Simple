#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum { ANNA = ACTS_BENCH_ANNA };

static uint64_t ask_for(uint8_t asking_part, uint64_t reference) {
    acts_asked event = acts_bench_question(ACTS_DELETE, asking_part, reference);
    return acts_bench_ask(&event);
}

static void t_the_text_is_kept_whole(ctest_t *test) {
    static char text[ACTS_TEXT_MOST + 1];
    static char scope[ACTS_SCOPE_MOST + 1];
    acts_asked event = acts_bench_question(ACTS_STANDING_YES, ACTS_PART_APPLICATION, 5);
    const acts_open *row;
    memset(text, 't', ACTS_TEXT_MOST);
    memset(scope, 's', ACTS_SCOPE_MOST);
    CHECK(test, acts_bench_open(false));
    row = acts_bench_row(acts_bench_ask_with(&event, text, scope, acts_bench_t0));
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->text_bytes, ACTS_TEXT_MOST);
    CHECK_EQ_U64(test, row->scope_bytes, ACTS_SCOPE_MOST);
    CHECK(test, memcmp(row->text, text, sizeof row->text) == 0);
    CHECK(test, memcmp(row->scope, scope, sizeof row->scope) == 0);
}

static void t_the_act_says_who_asks_for_what(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_STANDING_YES, ACTS_PART_APPLICATION, 5);
    const acts_open *row;
    event.whose = 8;
    event.asker_class = ACTS_ASKER_AGENT;
    CHECK(test, acts_bench_open(false));
    row = acts_bench_row(acts_bench_ask(&event));
    CHECK(test, row != NULL);
    CHECK(test, memcmp(row->subject_digest, event.subject_digest, sizeof row->subject_digest) == 0);
    CHECK_EQ_U64(test, row->kind, ACTS_STANDING_YES);
    CHECK_EQ_U64(test, row->reference, 5);
    CHECK_EQ_U64(test, row->whose, 8);
    CHECK_EQ_U64(test, row->asker, event.asker);
    CHECK_EQ_U64(test, row->asker_class, ACTS_ASKER_AGENT);
}

static uint32_t open_after(const acts_asked *event) {
    return acts_bench_ask(event) == 0u ? 0u : acts_bench_waiting()->count;
}

static void t_the_same_question_is_the_same_act(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_MONEY, 1);
    CHECK(test, acts_bench_open(false));
    CHECK_EQ_U64(test, open_after(&event), 1);
    CHECK_EQ_U64(test, open_after(&event), 1);
    CHECK_EQ_U64(test, evtest_output_count(&acts_bench_kit()->bench), 0);
    event.asking_part = ACTS_PART_KEYS;
    CHECK_EQ_U64(test, open_after(&event), 2);
    event.kind = ACTS_KEY;
    CHECK_EQ_U64(test, open_after(&event), 3);
    event.reference = 2;
    CHECK_EQ_U64(test, open_after(&event), 4);
    event.subject_digest[ACTS_DIGEST_BYTES - 1] ^= 1u;
    CHECK_EQ_U64(test, open_after(&event), 5);
}

static void t_the_first_text_and_end_stay_when_a_question_comes_again(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_MONEY, 1);
    int64_t end_us = event.until_us;
    const acts_open *row;
    uint64_t act;
    CHECK(test, acts_bench_open(false));
    act = acts_bench_ask_with(&event, "First.", "one", acts_bench_t0);
    event.until_us = acts_bench_t0 + acts_bench_minute_us;
    event.whose = 3;
    CHECK(test, acts_bench_ask_with(&event, "Another text.", "other", acts_bench_t0 + 1) != 0u);
    row = acts_bench_row(act);
    CHECK(test, row != NULL && acts_bench_waiting()->count == 1u);
    CHECK_EQ_I64(test, row->until_us, end_us);
    CHECK_EQ_U64(test, row->text_bytes, 6);
    CHECK_EQ_U64(test, row->scope_bytes, 3);
    CHECK_EQ_U64(test, row->whose, 0);
    CHECK(test, memcmp(row->text, "First.", 6) == 0 && memcmp(row->scope, "one", 3) == 0);
}

static void t_a_question_whose_act_is_over_is_new_before_the_clock_comes(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_MONEY, 1);
    uint64_t first;
    uint64_t second;
    event.until_us = acts_bench_t0 + 5;
    CHECK(test, acts_bench_open(false));
    first = acts_bench_ask(&event);
    event.until_us = acts_bench_t0 + 9;
    CHECK_EQ_I64(test, acts_may_ask(acts_bench_waiting(), &event, acts_bench_t0 + 4), ACTS_IS_KNOWN);
    CHECK_EQ_I64(test, acts_may_ask(acts_bench_waiting(), &event, acts_bench_t0 + 5), ACTS_IS_NEW);
    second = acts_bench_ask_with(&event, "Again.", "", acts_bench_t0 + 5);
    CHECK_EQ_U64(test, acts_bench_said(first), ACTS_LATE);
    CHECK_EQ_U64(test, acts_bench_said(second), 0);
    CHECK(test, acts_bench_row(first) == NULL && acts_bench_row(second) != NULL);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 1);
}

static void t_the_same_question_after_its_end_is_a_new_act(ctest_t *test) {
    uint64_t first = acts_bench_open(false) ? ask_for(ACTS_PART_QUESTIONS, 1) : 0u;
    uint64_t second;
    CHECK(test, first != 0u && acts_bench_end(first, ACTS_REFUSED, acts_bench_t0));
    second = ask_for(ACTS_PART_QUESTIONS, 1);
    CHECK(test, second != first && acts_bench_row(second) != NULL);
}

static bool fill(uint32_t first, uint32_t count, uint32_t asker) {
    for (uint32_t index = 0; index < count; index++) {
        acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, first + index);
        event.asker = asker;
        if (acts_bench_row(acts_bench_ask(&event)) == NULL) return false;
    }
    return true;
}

static void t_the_17th_of_one_asker_is_refused(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 17);
    acts_ended heard;
    uint64_t act;
    CHECK(test, acts_bench_open(false) && fill(1, ACTS_FROM_ONE_ASKER_MOST, event.asker));
    act = acts_bench_ask(&event);
    CHECK(test, acts_bench_row(act) == NULL && acts_bench_heard(act, &heard));
    CHECK_EQ_U64(test, heard.how, ACTS_REFUSED);
    CHECK(test, heard.reference == 17u && heard.asking_part == ACTS_PART_APPLICATION && heard.by_person == 0u);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, ACTS_FROM_ONE_ASKER_MOST);
    event.asker_class = ACTS_ASKER_AGENT;
    CHECK(test, acts_bench_row(acts_bench_ask(&event)) != NULL);
    event.asker = 3;
    event.reference = 18;
    CHECK(test, acts_bench_row(acts_bench_ask(&event)) != NULL);
}

static void t_the_65th_is_refused_and_nobody_is_pushed_out(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1000);
    uint64_t act;
    CHECK(test, acts_bench_open(false));
    for (uint32_t asker = 1; asker <= 4u; asker++) CHECK(test, fill(asker * 100u, ACTS_FROM_ONE_ASKER_MOST, asker));
    event.asker = 9;
    act = acts_bench_ask(&event);
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, ACTS_OPEN_MOST);
    CHECK_EQ_U64(test, acts_bench_waiting()->rows[0].reference, 100);
    CHECK(test, acts_bench_tick(acts_bench_t0 + acts_bench_week_us));
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ENDED), ACTS_OPEN_MOST);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_acts_that_are_over_take_no_place(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1000);
    int64_t end_us = acts_bench_t0 + acts_bench_week_us;
    uint64_t act;
    event.until_us = INT64_MAX;
    event.asker = 1;
    CHECK(test, acts_bench_open(false));
    for (uint32_t asker = 1; asker <= 4u; asker++) CHECK(test, fill(asker * 100u, ACTS_FROM_ONE_ASKER_MOST, asker));
    CHECK_EQ_I64(test, acts_may_ask(acts_bench_waiting(), &event, end_us - 1), ACTS_ASKER_FULL);
    CHECK_EQ_I64(test, acts_may_ask(acts_bench_waiting(), &event, end_us), ACTS_IS_NEW);
    act = acts_bench_ask_with(&event, "New.", "", end_us);
    CHECK_EQ_U64(test, acts_bench_count(ACTS_BENCH_ENDED), ACTS_OPEN_MOST);
    CHECK_EQ_U64(test, acts_bench_said(act), 0);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 1);
    CHECK_EQ_U64(test, acts_bench_waiting()->rows[0].act, act);
}

static void t_an_act_waits_seven_days_at_most(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    event.until_us = INT64_MAX;
    CHECK(test, acts_bench_open(false));
    CHECK_EQ_I64(test, acts_bench_row(acts_bench_ask(&event))->until_us, acts_bench_t0 + acts_bench_week_us);
    event.reference = 2;
    event.until_us = acts_bench_t0 + 1;
    CHECK_EQ_I64(test, acts_bench_row(acts_bench_ask(&event))->until_us, acts_bench_t0 + 1);
}

static void t_nobody_shortens_the_question_into_a_team(ctest_t *test) {
    acts_asked theirs = acts_bench_question(ACTS_INTO_TEAM, ACTS_PART_PEOPLE, 7);
    acts_asked ours = theirs;
    int64_t week_us = acts_bench_t0 + acts_bench_week_us;
    uint64_t act;
    theirs.asker = ANNA;
    theirs.until_us = acts_bench_t0 + 1;
    ours.until_us = INT64_MAX;
    CHECK(test, acts_bench_open(false));
    act = acts_bench_ask(&theirs);
    CHECK(test, acts_bench_ask(&ours) != 0u && acts_bench_waiting()->count == 1u);
    CHECK(test, acts_bench_tick(week_us - 1) && acts_bench_count(ACTS_BENCH_ENDED) == 0u);
    CHECK(test, acts_bench_row(act) != NULL && acts_bench_row(act)->until_us == week_us);
    CHECK(test, acts_bench_tick(week_us) && acts_bench_said(act) == ACTS_LATE);
}

static void t_a_question_into_a_team_is_never_late(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_INTO_TEAM, ACTS_PART_PEOPLE, 7);
    uint64_t act;
    event.until_us = acts_bench_t0;
    CHECK(test, acts_bench_open(false));
    act = acts_bench_ask(&event);
    CHECK_EQ_U64(test, acts_bench_said(act), 0);
    CHECK(test, acts_bench_row(act) != NULL);
}

static void t_a_question_whose_end_is_over_is_late(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    uint64_t act;
    event.until_us = acts_bench_t0;
    CHECK(test, acts_bench_open(false));
    act = acts_bench_ask(&event);
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_LATE);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_a_question_without_a_time_is_refused(ctest_t *test) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    uint64_t act;
    CHECK(test, acts_bench_open(false));
    act = acts_bench_ask_with(&event, "Delete.", "", INT64_MIN);
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_an_act_behind_a_question_is_not_in_the_list_of_open_ones(ctest_t *test) {
    uint64_t first = acts_bench_open_with_people() ? ask_for(ACTS_PART_QUESTIONS, 1) : 0u;
    uint64_t second = ask_for(ACTS_PART_MONEY, 1);
    uint64_t third = ask_for(ACTS_PART_QUESTIONS, 2);
    uint64_t fourth = ask_for(ACTS_PART_APPLICATION, 2);
    CHECK(test, acts_bench_row(first) != NULL && acts_bench_row(third) != NULL);
    CHECK(test, acts_listed(acts_bench_waiting(), 0) == acts_bench_row(second));
    CHECK(test, acts_listed(acts_bench_waiting(), 1) == acts_bench_row(fourth));
    CHECK(test, acts_listed(acts_bench_waiting(), 2) == NULL);
    CHECK(test, acts_bench_agree(first, ANNA, acts_bench_t0) && acts_bench_agreed(first));
}

CTEST_SUITE("acts_asked", {"the_text_is_kept_whole", t_the_text_is_kept_whole},
            {"the_act_says_who_asks_for_what", t_the_act_says_who_asks_for_what},
            {"the_same_question_is_the_same_act", t_the_same_question_is_the_same_act},
            {"the_first_text_and_end_stay_when_a_question_comes_again",
             t_the_first_text_and_end_stay_when_a_question_comes_again},
            {"a_question_whose_act_is_over_is_new_before_the_clock_comes",
             t_a_question_whose_act_is_over_is_new_before_the_clock_comes},
            {"acts_that_are_over_take_no_place", t_acts_that_are_over_take_no_place},
            {"the_same_question_after_its_end_is_a_new_act", t_the_same_question_after_its_end_is_a_new_act},
            {"the_17th_of_one_asker_is_refused", t_the_17th_of_one_asker_is_refused},
            {"the_65th_is_refused_and_nobody_is_pushed_out", t_the_65th_is_refused_and_nobody_is_pushed_out},
            {"an_act_waits_seven_days_at_most", t_an_act_waits_seven_days_at_most},
            {"nobody_shortens_the_question_into_a_team", t_nobody_shortens_the_question_into_a_team},
            {"a_question_into_a_team_is_never_late", t_a_question_into_a_team_is_never_late},
            {"a_question_whose_end_is_over_is_late", t_a_question_whose_end_is_over_is_late},
            {"a_question_without_a_time_is_refused", t_a_question_without_a_time_is_refused},
            {"an_act_behind_a_question_is_not_in_the_list_of_open_ones",
             t_an_act_behind_a_question_is_not_in_the_list_of_open_ones})
