#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, REVIEW = KEEP_BENCH_REVIEW, MACHINE = KEEP_BENCH_MACHINE, HUNDRED = 100 };

static void t_a_hundred_raises_of_one_cause_are_one_entry(ctest_t *test) {
    notice_keep_say say = keep_bench_says(MACHINE, 3, 1);
    CHECK(test, keep_bench_open(false));
    for (uint32_t index = 1; index <= HUNDRED; index++) {
        notice_kept kept;
        say.raise.source = index;
        say.raise.holds_up = index;
        CHECK(test, keep_bench_send(&say, START + index));
        CHECK(test, keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept));
        CHECK_EQ_U64(test, kept.number, 1);
        CHECK_EQ_U64(test, kept.change, index);
        CHECK_EQ_U64(test, kept.since_s, START + 1);
        CHECK_EQ_U64(test, evtest_output_count(&keep_bench_kit()->bench), 1);
    }
    CHECK_EQ_U64(test, keep_bench_rows(), 1);
    CHECK_EQ_U64(test, keep_bench_state()->book.last_number, 1);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->changed_s, START + HUNDRED);
    CHECK(test, keep_bench_replays());
}

static void t_an_equal_raise_stores_nothing(ctest_t *test) {
    notice_keep_say say = keep_bench_says(MACHINE, 3, 7);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_send(&say, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 1);
    CHECK(test, keep_bench_send(&say, START));
    CHECK(test, keep_bench_silent());
    say.raise.source = 8;
    CHECK(test, keep_bench_send(&say, START + 1));
    CHECK(test, keep_bench_silent());
    say.raise.source_system = 2;
    CHECK(test, keep_bench_send(&say, START + 2));
    CHECK(test, keep_bench_silent());
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->kept.raise.source, 7);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->changed_s, START);
}

static bool one_change(const notice_keep_say *say, uint16_t change) {
    notice_kept kept;
    return keep_bench_send(say, START + change) && keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept) &&
           kept.number == 1 && kept.change == change;
}

static void t_each_field_and_each_text_is_a_change(ctest_t *test) {
    notice_keep_say say = keep_bench_says(MACHINE, 3, 7);
    CHECK(test, keep_bench_open(true));
    CHECK(test, one_change(&say, 1));
    say.title = "Machine 3 is broken";
    CHECK(test, one_change(&say, 2));
    say.words = "Nobody has heard from Ada";
    CHECK(test, one_change(&say, 3));
    say.choices = "wait\n";
    say.raise.choices = 1;
    CHECK(test, one_change(&say, 4));
    say.choices = "stop\n";
    CHECK(test, one_change(&say, 5));
    say.raise.until_s = START + KEEP_BENCH_DAY;
    CHECK(test, one_change(&say, 6));
    say.raise.person = 3;
    CHECK(test, one_change(&say, 7));
    say.raise.facts = NOTICE_FACT_STANDS_STILL;
    CHECK(test, one_change(&say, 8));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->kept.level, NOTICE_NOW);
}

static void t_kind_and_subject_together_are_the_cause(ctest_t *test) {
    notice_keep_say say = keep_bench_says(MACHINE, 3, 1);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_send(&say, START));
    CHECK(test, keep_bench_raise(REVIEW, 3, 2, START));
    say.raise.subject[NOTICE_SUBJECT_BYTES - 1] = 1;
    CHECK(test, keep_bench_send(&say, START));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 3);
    CHECK_EQ_U64(test, keep_bench_state()->book.last_number, 3);
}

static void t_the_entry_holds_what_was_raised(ctest_t *test) {
    notice_keep_say say = keep_bench_says(REVIEW, 9, 4);
    notice_texts texts;
    const notice_row *row;
    CHECK(test, keep_bench_open(true));
    say.words = "Zwölf Zeilen";
    say.raise.person = 3;
    CHECK(test, keep_bench_send(&say, START));
    row = keep_bench_row(REVIEW, 9);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->kept.level, NOTICE_FOR_YOU);
    CHECK_EQ_U64(test, row->kept.step, NOTICE_STEP_PERSON);
    CHECK_EQ_U64(test, row->kept.since_s, START);
    CHECK_EQ_U64(test, row->step_since_s, START);
    CHECK_EQ_U64(test, row->kept.raise.person, 3);
    CHECK(test, notice_book_texts(&keep_bench_state()->book, 0, &texts));
    CHECK_EQ_U64(test, texts.words.len, strlen(say.words));
    CHECK(test, memcmp(texts.words.bytes, say.words, strlen(say.words)) == 0);
}

static bool comes_and_goes(uint32_t closed_s) {
    return keep_bench_open(true) && keep_bench_raise(MACHINE, 3, 1, START) && keep_bench_over(MACHINE, 3, 2, closed_s) &&
           !keep_bench_is_open(MACHINE, 3);
}

static bool opens_as(uint32_t closed_s, uint32_t again_s, uint64_t number, uint16_t change) {
    notice_kept kept;
    if (!comes_and_goes(closed_s) || !keep_bench_raise(MACHINE, 3, 3, again_s)) return false;
    if (!keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept) || kept.number != number || kept.change != change) return false;
    return kept.since_s == (number == 1 ? START : again_s) && keep_bench_open_rows() == 1 && keep_bench_rows() == number;
}

static void t_back_within_ten_minutes_is_the_same_entry(ctest_t *test) {
    uint32_t closed_s = START + KEEP_BENCH_HOUR;
    CHECK(test, opens_as(closed_s, closed_s, 1, 2));
    CHECK(test, opens_as(closed_s, closed_s + NOTICE_KEEP_COMES_BACK_S - 1, 1, 2));
    CHECK(test, opens_as(closed_s, closed_s + NOTICE_KEEP_COMES_BACK_S, 1, 2));
    CHECK(test, opens_as(closed_s, closed_s + NOTICE_KEEP_COMES_BACK_S + 1, 2, 1));
    CHECK(test, opens_as(closed_s, closed_s - KEEP_BENCH_DAY, 1, 2));
}

static void t_an_entry_that_comes_back_begins_its_steps_again(ctest_t *test) {
    notice_handed handed = {.number = 1, .kind = MACHINE, .change = 1, .step = NOTICE_STEP_OWNERS, .until_s = START + 9};
    const notice_row *row;
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 1, START));
    CHECK_EQ_I64(test, keep_bench_step(KEEP_BENCH_HANDED, &handed, sizeof handed, keep_bench_us(START)), EVTEST_OK);
    CHECK(test, keep_bench_over(MACHINE, 3, 2, START + 1));
    CHECK(test, keep_bench_raise(MACHINE, 3, 3, START + 5));
    row = keep_bench_row(MACHINE, 3);
    CHECK_EQ_U64(test, row->kept.step, NOTICE_STEP_LEAD);
    CHECK_EQ_U64(test, row->step_since_s, START + 5);
    CHECK_EQ_U64(test, row->step_until_s, 0);
    CHECK_EQ_U64(test, row->closed_s, 0);
}

static void last_change(uint8_t how) {
    static keep_state preset;
    memcpy(&preset, keep_bench_state(), sizeof preset);
    preset.book.rows[0].kept.change = UINT16_MAX;
    preset.book.rows[0].how = how;
    preset.book.rows[0].closed_s = how == 0 ? 0 : START;
    (void)evtest_kit_preset(keep_bench_kit(), "notice.book", &preset.book, sizeof preset.book);
}

static void t_after_the_last_change_a_new_entry_begins(ctest_t *test) {
    notice_keep_say say = keep_bench_says(MACHINE, 3, 2);
    notice_closed closed;
    notice_kept kept;
    say.raise.holds_up = 4;
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 1, START));
    last_change(0);
    CHECK(test, keep_bench_send(&say, START + 9));
    CHECK(test, keep_bench_heard(KEEP_BENCH_CLOSED, 0, &closed, sizeof closed));
    CHECK_EQ_U64(test, closed.number, 1);
    CHECK_EQ_U64(test, closed.how, NOTICE_HOW_OLD);
    CHECK(test, keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept));
    CHECK_EQ_U64(test, kept.number, 2);
    CHECK_EQ_U64(test, kept.change, 1);
    CHECK_EQ_U64(test, kept.since_s, START);
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 1, START));
    last_change(NOTICE_HOW_ANSWERED);
    CHECK(test, keep_bench_send(&say, START + 9));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->kept.number, 2);
}

static void t_a_time_nobody_knows_is_the_last_one_known(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 1, 1, 0));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 1)->kept.since_s, 1);
    CHECK(test, keep_bench_raise(MACHINE, 2, 2, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 3, 0));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->kept.since_s, START);
    CHECK(test, keep_bench_over(MACHINE, 3, 4, START + 7));
    CHECK(test, keep_bench_raise(MACHINE, 4, 5, 0));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 4)->kept.since_s, START + 7);
    CHECK_EQ_I64(test, keep_bench_step(KEEP_BENCH_MANY, &(notice_keep_many){0}, sizeof(notice_keep_many), INT64_MAX), EVTEST_OK);
}

CTEST_SUITE("notice_keep_cause", {"a_hundred_raises_of_one_cause_are_one_entry", t_a_hundred_raises_of_one_cause_are_one_entry},
            {"an_equal_raise_stores_nothing", t_an_equal_raise_stores_nothing},
            {"each_field_and_each_text_is_a_change", t_each_field_and_each_text_is_a_change},
            {"kind_and_subject_together_are_the_cause", t_kind_and_subject_together_are_the_cause},
            {"the_entry_holds_what_was_raised", t_the_entry_holds_what_was_raised},
            {"back_within_ten_minutes_is_the_same_entry", t_back_within_ten_minutes_is_the_same_entry},
            {"an_entry_that_comes_back_begins_its_steps_again", t_an_entry_that_comes_back_begins_its_steps_again},
            {"after_the_last_change_a_new_entry_begins", t_after_the_last_change_a_new_entry_begins},
            {"a_time_nobody_knows_is_the_last_one_known", t_a_time_nobody_knows_is_the_last_one_known})
