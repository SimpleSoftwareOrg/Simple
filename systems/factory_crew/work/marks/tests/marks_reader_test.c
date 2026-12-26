#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

static void t_a_finding_counts_only_when_it_led_to_a_change(ctest_t *test) {
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    marks_key author_key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "hand");
    uint64_t author;
    uint64_t reader;
    const scorebook_cell *cell;
    CHECK(test, marks_bench_open());
    author = marks_bench_give_seat(50, CREW_JOB_CODER, CREW_PLAIN, "hand");
    reader = marks_bench_give_seat(50, CREW_JOB_READER, CREW_PLAIN, "eye");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 50, .judging_run = reader,
                                                      .findings = 3, .right = 0, .judge = CREW_JUDGE_READER,
                                                      .result = CREW_SENT_BACK}));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).hits, 0);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).of, 3);
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 50, .judging_run = reader,
                                                      .findings = 3, .right = 1, .judge = CREW_JUDGE_READER,
                                                      .result = CREW_SENT_BACK}));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).hits, 1);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).of, 3);
    cell = &marks_bench_book()->cells[1];
    CHECK_EQ_U64(test, cell->pieces[0].right, 1);
    CHECK_EQ_U64(test, cell->pieces[0].findings, 3);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &author_key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).pieces,
                 1);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &author_key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).hits, 0);
    CHECK(test, marks_bench_folds_again());
}

static void check_missed_most(ctest_t *test, uint64_t author, uint64_t reader) {
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    crew_work_judged missed = {.run = author, .item = 60, .judging_run = reader, .findings = SCOREBOOK_FINDINGS_MOST,
                               .judge = CREW_JUDGE_PERSON, .result = CREW_MISSED};
    CHECK(test, marks_bench_judge(&missed));
    CHECK(test, marks_bench_judge(&missed));
    CHECK_EQ_U64(test, marks_bench_book()->bad_judgements, 0);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_FAULTS_NAMED, marks_bench_now()).of,
                 SCOREBOOK_FINDINGS_MOST + 3);
}

static void t_missed_preserves_findings_and_vice_versa(ctest_t *test) {
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    uint64_t author;
    uint64_t reader;
    scorebook_share named;
    CHECK(test, marks_bench_open());
    author = marks_bench_give_seat(60, CREW_JOB_CODER, CREW_PLAIN, "hand");
    reader = marks_bench_give_seat(60, CREW_JOB_READER, CREW_PLAIN, "eye");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 60, .judging_run = reader,
                                                      .findings = 4, .right = 2, .judge = CREW_JUDGE_READER,
                                                      .result = CREW_SENT_BACK}));
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 60, .judging_run = reader,
                                                      .findings = 0, .right = 0, .judge = CREW_JUDGE_RELEASE,
                                                      .result = CREW_MISSED}));
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 60, .judging_run = reader,
                                                      .findings = 2, .right = 0, .judge = CREW_JUDGE_PERSON,
                                                      .result = CREW_MISSED}));
    named = marks_look(marks_bench_book(), &reader_key, SCOREBOOK_FAULTS_NAMED, marks_bench_now());
    CHECK_EQ_U64(test, named.hits, 2);
    CHECK_EQ_U64(test, named.of, 5);
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 60, .judging_run = reader,
                                                      .findings = 5, .right = 3, .judge = CREW_JUDGE_READER,
                                                      .result = CREW_SENT_BACK}));
    named = marks_look(marks_bench_book(), &reader_key, SCOREBOOK_FAULTS_NAMED, marks_bench_now());
    CHECK_EQ_U64(test, named.hits, 3);
    CHECK_EQ_U64(test, named.of, 6);
    check_missed_most(test, author, reader);
}

static void t_late_words_about_a_gone_reading(ctest_t *test) {
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    uint64_t author;
    uint64_t old_reader;
    uint64_t new_reader;
    crew_work_judged event = {.item = 1, .findings = 4, .judge = CREW_JUDGE_READER, .result = CREW_SENT_BACK};
    CHECK(test, marks_bench_open());
    author = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "hand");
    old_reader = marks_bench_give_seat(1, CREW_JOB_READER, CREW_PLAIN, "eye");
    for (uint64_t item = 2; item <= SCOREBOOK_PIECES + 1; item++) {
        CHECK(test, marks_bench_give_seat(item, CREW_JOB_READER, CREW_PLAIN, "eye") != 0);
    }
    new_reader = marks_bench_give_seat(1, CREW_JOB_READER, CREW_PLAIN, "eye");
    event.run = author;
    event.judging_run = new_reader;
    event.right = 3;
    CHECK(test, marks_bench_judge(&event));
    event.judging_run = old_reader;
    event.right = 0;
    CHECK(test, marks_bench_judge(&event));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).hits, 3);
    event.result = CREW_MISSED;
    CHECK(test, marks_bench_judge(&event));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_FAULTS_NAMED, marks_bench_now()).of, 3);
    CHECK_EQ_U64(test, marks_bench_book()->gone_pieces, 2);
    CHECK(test, marks_bench_folds_again());
}

static void t_clean_pass_adds_no_zero_read_piece(ctest_t *test) {
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    uint64_t author;
    uint64_t reader;
    CHECK(test, marks_bench_open());
    author = marks_bench_give_seat(70, CREW_JOB_CODER, CREW_PLAIN, "hand");
    reader = marks_bench_give_seat(70, CREW_JOB_READER, CREW_PLAIN, "eye");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = author, .item = 70, .judging_run = reader,
                                                      .findings = 0, .right = 0, .judge = CREW_JUDGE_READER,
                                                      .result = CREW_PASSED}));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_RIGHT_FINDINGS, marks_bench_now()).pieces,
                 0);
}

static void check_bad_judgement(ctest_t *test, const crew_work_judged *event, uint32_t want_bad) {
    CHECK(test, marks_bench_judge(event));
    CHECK_EQ_U64(test, marks_bench_book()->bad_judgements, want_bad);
}

static void check_missed_refused(ctest_t *test, uint64_t other, uint64_t reader) {
    marks_key author_key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "hand");
    marks_key reader_key = marks_bench_key(CREW_JOB_READER, CREW_PLAIN, "eye");
    check_bad_judgement(test, &(crew_work_judged){other, 80, reader, 1, 0, CREW_JUDGE_RELEASE, CREW_MISSED, {0}}, 9);
    CHECK(test, marks_bench_judge(&(crew_work_judged){9999, 80, reader, 1, 0, CREW_JUDGE_RELEASE, CREW_MISSED, {0}}));
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs, 2);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &author_key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).pieces,
                 0);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &reader_key, SCOREBOOK_FAULTS_NAMED, marks_bench_now()).pieces, 0);
}

static void check_invalid_reader_cases(ctest_t *test, uint64_t author, uint64_t reader) {
    marks_key author_key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "hand");
    check_bad_judgement(test, &(crew_work_judged){author, 80, reader, 2, 3, CREW_JUDGE_READER, CREW_SENT_BACK, {0}}, 1);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &author_key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).pieces, 0);
    check_bad_judgement(test, &(crew_work_judged){author, 80, reader, SCOREBOOK_FINDINGS_MOST + 1, 0,
                                                  CREW_JUDGE_READER, CREW_SENT_BACK, {0}}, 2);
    check_bad_judgement(test, &(crew_work_judged){author, 80, reader, 0, 0, CREW_JUDGE_READER, CREW_LANDED, {0}}, 3);
    check_bad_judgement(test, &(crew_work_judged){author, 80, 0, 0, 0, CREW_JUDGE_CHECKS, CREW_LANDED, {0}}, 4);
    check_bad_judgement(test, &(crew_work_judged){author, 80, 0, 0, 0, CREW_JUDGE_RELEASE, CREW_MISSED, {0}}, 5);
    check_bad_judgement(test, &(crew_work_judged){author, 80, reader, 1, 0, CREW_JUDGE_CHECKS, CREW_MISSED, {0}}, 6);
    check_bad_judgement(test, &(crew_work_judged){author, 80, reader, 0, 0, CREW_JUDGE_READER, CREW_UNDONE, {0}}, 7);
}

static void t_invalid_judgements_are_refused(ctest_t *test) {
    uint64_t author;
    uint64_t reader;
    uint64_t other;
    marks_key author_key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "hand");
    CHECK(test, marks_bench_open());
    author = marks_bench_give_seat(80, CREW_JOB_CODER, CREW_PLAIN, "hand");
    reader = marks_bench_give_seat(80, CREW_JOB_READER, CREW_PLAIN, "eye");
    other = marks_bench_give_seat(81, CREW_JOB_READER, CREW_PLAIN, "eye");
    check_invalid_reader_cases(test, author, reader);
    check_bad_judgement(test, &(crew_work_judged){author, 80, other, 1, 0, CREW_JUDGE_READER, CREW_SENT_BACK, {0}}, 8);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &author_key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).pieces, 0);
    CHECK(test, marks_bench_judge(&(crew_work_judged){author, 80, 9999, 1, 0, CREW_JUDGE_READER, CREW_SENT_BACK, {0}}));
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs, 1);
    check_missed_refused(test, other, reader);
}

CTEST_SUITE("marks_reader",
            {"a_finding_counts_only_when_it_led_to_a_change", t_a_finding_counts_only_when_it_led_to_a_change},
            {"missed_preserves_findings_and_vice_versa", t_missed_preserves_findings_and_vice_versa},
            {"late_words_about_a_gone_reading", t_late_words_about_a_gone_reading},
            {"clean_pass_adds_no_zero_read_piece", t_clean_pass_adds_no_zero_read_piece},
            {"invalid_judgements_are_refused", t_invalid_judgements_are_refused})
