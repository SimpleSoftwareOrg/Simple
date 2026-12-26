#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

enum { QUESTION = 42, RUN = 1 };

static const crew_wait_asked first_wait = {.run = RUN, .key = 1, .about = QUESTION, .what = CREW_WAIT_FOR_ANSWER};
static const crew_wait_asked second_wait = {.run = RUN, .key = 2, .about = QUESTION, .what = CREW_WAIT_FOR_ANSWER};

static void check_good_ends(ctest_t *test, uint32_t count, uint64_t good_seq) {
    crew_wait_over over = {0};
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), count);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_HAPPENED);
    CHECK_EQ_U64(test, over.result, good_seq);
}

static void check_refused(ctest_t *test, const crew_talk_answered *answered) {
    uint64_t good_seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&first_wait));
    CHECK(test, waits_bench_answer_raw(answered, NULL));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_bench_book()->happened_next, 0);
    CHECK(test, waits_bench_fold_answered(answered));
    CHECK_EQ_U64(test, waits_bench_book()->happened_next, 0);
    CHECK(test, waits_bench_answer(QUESTION, &good_seq));
    check_good_ends(test, 1, good_seq);
    CHECK(test, waits_bench_ask(&second_wait));
    check_good_ends(test, 1, good_seq);
    CHECK(test, waits_bench_folds_again());
}

static void check_taken(ctest_t *test, const crew_talk_answered *answered) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&first_wait));
    CHECK(test, waits_bench_answer_raw(answered, &seq));
    check_good_ends(test, 1, seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_answer_without_author_is_refused(ctest_t *test) {
    for (uint8_t by_whom = CREW_TALK_BY_PERSON; by_whom <= CREW_TALK_BY_AGENT; by_whom++) {
        crew_talk_answered answered = {.said = QUESTION, .text_bytes = 1, .by_whom = by_whom, .choice = 1};
        check_refused(test, &answered);
    }
}

static void t_answer_without_choice_and_text_is_refused(ctest_t *test) {
    for (uint8_t by_whom = CREW_TALK_BY_PERSON; by_whom <= CREW_TALK_BY_AGENT; by_whom++) {
        crew_talk_answered answered = {.said = QUESTION, .author = 7, .by_whom = by_whom};
        check_refused(test, &answered);
    }
}

static void t_default_with_author_is_refused(ctest_t *test) {
    crew_talk_answered answered = {.said = QUESTION, .author = 7, .by_whom = CREW_TALK_BY_DEFAULT, .choice = 1};
    check_refused(test, &answered);
}

static void t_default_with_text_is_refused(ctest_t *test) {
    crew_talk_answered answered = {.said = QUESTION, .text_bytes = 1, .by_whom = CREW_TALK_BY_DEFAULT, .choice = 1};
    check_refused(test, &answered);
}

static void t_default_without_choice_is_refused(ctest_t *test) {
    crew_talk_answered answered = {.said = QUESTION, .by_whom = CREW_TALK_BY_DEFAULT};
    check_refused(test, &answered);
}

static void t_seal_of_no_person_is_refused(ctest_t *test) {
    crew_talk_answered by_default = {.said = QUESTION, .by_whom = CREW_TALK_BY_DEFAULT, .choice = 1, .text_seal = 1};
    for (uint8_t by_whom = CREW_TALK_BY_LEAD; by_whom <= CREW_TALK_BY_AGENT; by_whom++) {
        crew_talk_answered answered = {
            .said = QUESTION, .author = 7, .text_bytes = 41, .by_whom = by_whom, .choice = 1, .text_seal = 1};
        check_refused(test, &answered);
    }
    check_refused(test, &by_default);
}

static void t_whole_answers_end_the_wait(ctest_t *test) {
    crew_talk_answered by_default = {.said = QUESTION, .by_whom = CREW_TALK_BY_DEFAULT, .choice = 1};
    crew_talk_answered sealed = {
        .said = QUESTION, .author = 7, .text_bytes = 41, .by_whom = CREW_TALK_BY_PERSON, .text_seal = 1};
    for (uint8_t by_whom = CREW_TALK_BY_PERSON; by_whom <= CREW_TALK_BY_AGENT; by_whom++) {
        crew_talk_answered only_choice = {.said = QUESTION, .author = 7, .by_whom = by_whom, .choice = 1};
        crew_talk_answered only_text = {.said = QUESTION, .author = 7, .text_bytes = 1, .by_whom = by_whom};
        check_taken(test, &only_choice);
        check_taken(test, &only_text);
    }
    check_taken(test, &by_default);
    check_taken(test, &sealed);
}

static void t_refused_answer_leaves_pending_matches(ctest_t *test) {
    crew_talk_answered refused = {.said = QUESTION, .by_whom = CREW_TALK_BY_PERSON, .choice = 1};
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked first = {.run = run, .key = 1, .about = QUESTION, .what = CREW_WAIT_FOR_ANSWER};
        crew_wait_asked second = {.run = run, .key = 2, .about = QUESTION, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&first));
        CHECK(test, waits_bench_ask(&second));
    }
    CHECK(test, waits_bench_answer(QUESTION, NULL));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK(test, waits_bench_answer_raw(&refused, NULL));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_answer",
            {"answer_without_author_is_refused", t_answer_without_author_is_refused},
            {"answer_without_choice_and_text_is_refused", t_answer_without_choice_and_text_is_refused},
            {"default_with_author_is_refused", t_default_with_author_is_refused},
            {"default_with_text_is_refused", t_default_with_text_is_refused},
            {"default_without_choice_is_refused", t_default_without_choice_is_refused},
            {"seal_of_no_person_is_refused", t_seal_of_no_person_is_refused},
            {"whole_answers_end_the_wait", t_whole_answers_end_the_wait},
            {"refused_answer_leaves_pending_matches", t_refused_answer_leaves_pending_matches})
