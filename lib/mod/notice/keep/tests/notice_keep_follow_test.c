#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, ACT = KEEP_BENCH_ACT, DAY = KEEP_BENCH_DAY, LATER = NOTICE_KEEP_LATER_S, PEOPLE = NOTICE_BOOK_PUT_OFF_MOST };

static bool open_with_one(uint32_t until_s) {
    notice_keep_say say = keep_bench_says(ACT, 3, 5);
    say.raise.choices = 2;
    say.choices = "yes\nno\n";
    say.raise.until_s = until_s;
    return keep_bench_open(true) && keep_bench_send(&say, START);
}

static bool followed(uint16_t kind, const void *event, uint32_t bytes, uint32_t at_s) {
    return keep_bench_step(kind, event, bytes, keep_bench_us(at_s)) == EVTEST_OK && keep_bench_silent();
}

static bool answer(uint64_t number, uint8_t choice) {
    notice_answered answered = {.number = number, .source = 5, .person = 4, .kind = ACT, .change = 1, .source_system = 1,
                                .choice = choice, .way = NOTICE_WAY_TOUCH, .act = 7};
    return followed(KEEP_BENCH_ANSWERED, &answered, sizeof answered, START + 1);
}

static bool close_entry(uint64_t number, uint8_t how, uint32_t person, uint32_t at_s) {
    notice_closed closed = {.number = number, .how = how, .person = person};
    return followed(KEEP_BENCH_CLOSED, &closed, sizeof closed, at_s);
}

static void t_an_answer_and_its_end_stand_in_the_row(ctest_t *test) {
    const notice_row *row;
    CHECK(test, open_with_one(0));
    CHECK(test, answer(1, 2));
    CHECK(test, close_entry(1, NOTICE_HOW_ANSWERED, 4, START + 2));
    CHECK(test, close_entry(1, NOTICE_HOW_OLD, 5, START + 3));
    row = keep_bench_row(ACT, 3);
    CHECK_EQ_U64(test, row->choice, 2);
    CHECK_EQ_U64(test, row->way, NOTICE_WAY_TOUCH);
    CHECK_EQ_U64(test, row->answered_change, 1);
    CHECK_EQ_U64(test, row->how, NOTICE_HOW_ANSWERED);
    CHECK_EQ_U64(test, row->by_person, 4);
    CHECK_EQ_U64(test, row->closed_s, START + 2);
}

static void t_a_question_back_waits_for_the_next_change(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 3, 6);
    const notice_row *row = &keep_bench_state()->book.rows[0];
    CHECK(test, open_with_one(0));
    CHECK(test, answer(1, 0));
    CHECK_EQ_U64(test, row->how, 0);
    CHECK_EQ_U64(test, row->way, 0);
    CHECK_EQ_U64(test, row->answered_change, row->kept.change);
    CHECK(test, keep_bench_send(&say, START + 3));
    CHECK_EQ_U64(test, row->answered_change, 1);
    CHECK_EQ_U64(test, row->kept.change, 2);
}

static void t_who_has_it_stays_when_the_entry_changes(ctest_t *test) {
    notice_handed handed = {.number = 1, .kind = ACT, .change = 1, .step = NOTICE_STEP_PERSON, .to_whom = 8, .until_s = START + 99};
    notice_keep_say say = keep_bench_says(ACT, 3, 6);
    const notice_row *row = &keep_bench_state()->book.rows[0];
    notice_kept kept;
    CHECK(test, open_with_one(0));
    CHECK(test, followed(KEEP_BENCH_HANDED, &handed, sizeof handed, START + 5));
    CHECK(test, keep_bench_send(&say, START + 9));
    CHECK(test, keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept));
    CHECK_EQ_U64(test, kept.step, NOTICE_STEP_PERSON);
    CHECK_EQ_U64(test, row->kept.step, NOTICE_STEP_PERSON);
    CHECK_EQ_U64(test, row->to_whom, 8);
    CHECK_EQ_U64(test, row->step_since_s, START + 5);
    CHECK_EQ_U64(test, row->step_until_s, START + 99);
}

static void t_a_change_behind_a_new_step_does_not_take_it_back(ctest_t *test) {
    static struct { notice_kept kept; unsigned char title[8]; } stored;
    notice_handed handed = {.number = 1, .kind = ACT, .change = 1, .step = NOTICE_STEP_OWNERS};
    evtest_event event = {.kind = KEEP_BENCH_KEPT, .len = sizeof stored.kept + 1, .payload = &stored, .time_us = keep_bench_us(START + 6)};
    CHECK(test, open_with_one(0));
    stored.kept = keep_bench_row(ACT, 3)->kept;
    stored.kept.change = 2;
    stored.kept.raise.title_bytes = 1;
    stored.kept.raise.words_bytes = 0;
    stored.kept.raise.choices_bytes = 0;
    stored.title[0] = 'x';
    CHECK(test, followed(KEEP_BENCH_HANDED, &handed, sizeof handed, START + 5));
    CHECK_EQ_I64(test, evtest_kit_fold(keep_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, keep_bench_row(ACT, 3)->kept.change, 2);
    CHECK_EQ_U64(test, keep_bench_row(ACT, 3)->kept.step, NOTICE_STEP_OWNERS);
}

static bool put_off(uint32_t person, uint32_t until_s, uint32_t at_s) {
    notice_later later = {.number = 1, .person = person, .until_s = until_s};
    return followed(KEEP_BENCH_LATER, &later, sizeof later, at_s);
}

static uint32_t off_until(uint32_t person) {
    const notice_row *row = &keep_bench_state()->book.rows[0];
    for (uint32_t index = 0; index < PEOPLE; index++) {
        if (row->put_off[index].person == person) return row->put_off[index].until_s;
    }
    return 0;
}

static void t_putting_off_ends_after_seven_days_and_with_the_wait(ctest_t *test) {
    CHECK(test, open_with_one(0));
    CHECK(test, put_off(3, START + LATER + 1, START));
    CHECK_EQ_U64(test, off_until(3), 0);
    CHECK(test, put_off(3, START, START));
    CHECK_EQ_U64(test, off_until(3), 0);
    CHECK(test, put_off(3, START + LATER, START));
    CHECK_EQ_U64(test, off_until(3), START + LATER);
    CHECK(test, put_off(3, START + 5, START));
    CHECK_EQ_U64(test, off_until(3), START + 5);
    CHECK_EQ_U64(test, keep_bench_state()->book.rows[0].put_off[1].person, 0);
    CHECK(test, open_with_one(START + DAY));
    CHECK(test, put_off(3, START + DAY + 1, START));
    CHECK_EQ_U64(test, off_until(3), 0);
    CHECK(test, put_off(3, START + DAY, START));
    CHECK_EQ_U64(test, off_until(3), START + DAY);
}

static void t_eight_people_can_put_it_off(ctest_t *test) {
    CHECK(test, open_with_one(0));
    for (uint32_t person = 1; person <= PEOPLE; person++) CHECK(test, put_off(person, START + 100 + person, START));
    CHECK(test, put_off(PEOPLE + 1, START + 500, START + 100));
    CHECK_EQ_U64(test, off_until(PEOPLE + 1), 0);
    CHECK(test, put_off(PEOPLE + 1, START + 500, START + 101));
    CHECK_EQ_U64(test, off_until(PEOPLE + 1), START + 500);
    CHECK_EQ_U64(test, off_until(1), 0);
    CHECK_EQ_U64(test, off_until(2), START + 102);
}

static void t_what_names_no_open_entry_changes_nothing(ctest_t *test) {
    notice_handed handed = {.number = 2, .kind = ACT, .change = 1, .step = NOTICE_STEP_OWNERS};
    CHECK(test, open_with_one(0));
    CHECK(test, answer(2, 1));
    CHECK(test, close_entry(2, NOTICE_HOW_OLD, 0, START));
    CHECK(test, followed(KEEP_BENCH_HANDED, &handed, sizeof handed, START));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1);
    CHECK_EQ_U64(test, keep_bench_row(ACT, 3)->kept.step, NOTICE_STEP_LEAD);
    CHECK_EQ_U64(test, keep_bench_state()->book.last_number, 1);
}

CTEST_SUITE("notice_keep_follow", {"an_answer_and_its_end_stand_in_the_row", t_an_answer_and_its_end_stand_in_the_row},
            {"a_question_back_waits_for_the_next_change", t_a_question_back_waits_for_the_next_change},
            {"who_has_it_stays_when_the_entry_changes", t_who_has_it_stays_when_the_entry_changes},
            {"a_change_behind_a_new_step_does_not_take_it_back", t_a_change_behind_a_new_step_does_not_take_it_back},
            {"putting_off_ends_after_seven_days_and_with_the_wait", t_putting_off_ends_after_seven_days_and_with_the_wait},
            {"eight_people_can_put_it_off", t_eight_people_can_put_it_off},
            {"what_names_no_open_entry_changes_nothing", t_what_names_no_open_entry_changes_nothing})
