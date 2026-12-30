#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, SECOND = CONSENTBOOK_BENCH_SECOND_TEXT, BOTH = CONSENTBOOK_USE_AND_TAPS };

static const consentbook_person *const waiter = &consentbook_bench_waiter;
static const consentbook_person *const visitor = &consentbook_bench_visitor;

static bool open_with(uint8_t word) {
    const consentbook_settings settings = consentbook_bench_settings(word, FIRST);
    return consentbook_bench_open(&settings);
}

static void t_nobody_answers_for_somebody_else(ctest_t *test) {
    const consentbook_wanted content = consentbook_bench_asked(visitor, BOTH, CONSENTBOOK_NO, SECOND);
    const consentbook_wanted expected = consentbook_bench_asked(waiter, BOTH, CONSENTBOOK_NO, SECOND);
    consentbook_wanted event;
    CHECK(test, open_with(CONSENTBOOK_ON));
    CHECK(test, consentbook_wanted_of(waiter, &content, &event));
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    CHECK_EQ_U64(test, consentbook_bench_send(&event, consentbook_bench_t0), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_book()->count, 1);
}

static bool good(uint8_t person_class, uint8_t sorts, uint8_t answer) {
    const consentbook_person person = {.number = 1, .person_class = person_class};
    const consentbook_wanted content = {.sorts = sorts, .answer = answer};
    consentbook_wanted event;
    return consentbook_wanted_of(&person, &content, &event);
}

static void t_a_content_out_of_range_is_no_request(ctest_t *test) {
    CHECK(test, good(CONSENTBOOK_STAFF, CONSENTBOOK_USE, CONSENTBOOK_YES) && good(CONSENTBOOK_GUEST, BOTH, CONSENTBOOK_NO));
    CHECK(test, !good(0, BOTH, CONSENTBOOK_NO) && !good(3, BOTH, CONSENTBOOK_NO));
    CHECK(test, !good(CONSENTBOOK_STAFF, 0, CONSENTBOOK_NO) && !good(CONSENTBOOK_STAFF, 4, CONSENTBOOK_NO));
    CHECK(test, !good(CONSENTBOOK_STAFF, BOTH, 0) && !good(CONSENTBOOK_STAFF, BOTH, 3));
}

static void t_the_spare_bytes_of_a_content_are_left_behind(ctest_t *test) {
    consentbook_wanted content = consentbook_bench_asked(visitor, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST);
    const consentbook_wanted expected = content;
    consentbook_wanted event;
    content.spare_byte = 1;
    content.spare_code = 1;
    content.spare_number = 1;
    CHECK(test, consentbook_wanted_of(visitor, &content, &event));
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
}

static void t_one_number_in_two_classes_is_two_people(ctest_t *test) {
    const consentbook_person guest = {.number = consentbook_bench_waiter.number, .person_class = CONSENTBOOK_GUEST};
    CHECK(test, open_with(CONSENTBOOK_ASK));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(&guest, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_say(&guest, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_book()->count, 2);
}

static void t_each_refusal_says_why_and_is_counted(ctest_t *test) {
    const consentbook_person nobody = {.person_class = CONSENTBOOK_GUEST};
    const consentbook_book *book = consentbook_bench_book();
    consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_OFF, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_SWITCH_OFF);
    CHECK_EQ_U64(test, consentbook_bench_say(&nobody, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_UNKNOWN_PERSON);
    CHECK_EQ_U64(test, consentbook_bench_say(&nobody, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_UNKNOWN_PERSON);
    settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    settings.persons_most = 0;
    CHECK(test, consentbook_bench_restart(&settings));
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_YES, SECOND), CONSENTBOOK_TEXT_NOT_IN_FORCE);
    }
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_FULL);
    }
    CHECK_EQ_U64(test, book->refused[CONSENTBOOK_SWITCH_OFF - 1], 1);
    CHECK_EQ_U64(test, book->refused[CONSENTBOOK_UNKNOWN_PERSON - 1], 2);
    CHECK_EQ_U64(test, book->refused[CONSENTBOOK_TEXT_NOT_IN_FORCE - 1], 3);
    CHECK_EQ_U64(test, book->refused[CONSENTBOOK_FULL - 1], 4);
    CHECK_EQ_U64(test, book->count, 0);
    CHECK_EQ_U64(test, book->ignored, 0);
}

static void expect_answer(ctest_t *test, const consentbook_answer *given, uint8_t answer, int64_t time_us) {
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    memset(text, answer == 0 ? 0 : FIRST, sizeof text);
    CHECK_EQ_U64(test, given->answer, answer);
    CHECK_EQ_I64(test, given->time_us, time_us);
    CHECK_EQ_MEM(test, given->text, sizeof text, text, sizeof text);
}

static consentbook_view view;

static void look(const consentbook_person *person, uint8_t text) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, text);
    const consentbook_reading from = {.settings = &settings, .book = consentbook_bench_book()};
    memset(&view, SECOND, sizeof view);
    consentbook_look(&from, person, &view);
}

static void answer_twice(ctest_t *test) {
    const consentbook_wanted use = consentbook_bench_asked(visitor, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST);
    const consentbook_wanted taps = consentbook_bench_asked(visitor, CONSENTBOOK_TAPS, CONSENTBOOK_NO, FIRST);
    CHECK(test, open_with(CONSENTBOOK_ASK));
    CHECK_EQ_U64(test, consentbook_bench_send(&use, consentbook_bench_t0 + 5), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_send(&taps, consentbook_bench_t0 + 9), CONSENTBOOK_TAKEN);
}

static void t_the_view_shows_switch_answers_and_texts(ctest_t *test) {
    answer_twice(test);
    look(visitor, FIRST);
    CHECK_EQ_U64(test, view.switch_word, CONSENTBOOK_ASK);
    expect_answer(test, &view.answers[0], CONSENTBOOK_YES, consentbook_bench_t0 + 5);
    expect_answer(test, &view.answers[1], CONSENTBOOK_NO, consentbook_bench_t0 + 9);
    CHECK(test, view.words[0] == CONSENTBOOK_ON && view.words[1] == CONSENTBOOK_OFF);
    look(visitor, SECOND);
    expect_answer(test, &view.answers[0], CONSENTBOOK_YES, consentbook_bench_t0 + 5);
    CHECK(test, view.words[0] == CONSENTBOOK_ASK && view.words[1] == CONSENTBOOK_OFF);
    look(waiter, FIRST);
    expect_answer(test, &view.answers[0], 0, 0);
    expect_answer(test, &view.answers[1], 0, 0);
    CHECK(test, view.words[0] == CONSENTBOOK_ASK && view.words[1] == CONSENTBOOK_ASK);
}

static consentbook_wanted in_language(const consentbook_person *person, uint8_t answer, const char *language) {
    consentbook_wanted event = consentbook_bench_asked(person, BOTH, answer, FIRST);
    memcpy(event.language, language, sizeof event.language);
    return event;
}

static void expect_language(ctest_t *test, const consentbook_person *person, const char *language) {
    look(person, FIRST);
    for (uint32_t index = 0; index < CONSENTBOOK_SORTS; index++) {
        CHECK_EQ_MEM(test, view.answers[index].language, CONSENTBOOK_LANGUAGE_BYTES, language, CONSENTBOOK_LANGUAGE_BYTES);
    }
}

static void t_a_yes_counts_in_each_language_of_one_version(ctest_t *test) {
    static const char *const languages[] = {"bg", "en", "az", "za"};
    CHECK(test, open_with(CONSENTBOOK_ASK));
    for (uint32_t index = 0; index < sizeof languages / sizeof languages[0]; index++) {
        const consentbook_wanted content = in_language(waiter, CONSENTBOOK_YES, languages[index]);
        consentbook_wanted event;
        CHECK(test, consentbook_wanted_of(visitor, &content, &event));
        CHECK_EQ_U64(test, consentbook_bench_send(&event, consentbook_bench_t0), CONSENTBOOK_TAKEN);
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
        expect_language(test, visitor, languages[index]);
    }
    expect_language(test, waiter, "\0\0");
}

static void send_unclean(ctest_t *test, const char *language) {
    const consentbook_wanted unclean = in_language(visitor, CONSENTBOOK_NO, language);
    const consentbook_wanted clean = in_language(visitor, CONSENTBOOK_NO, "\0\0");
    ev_head head = {0};
    const unsigned char *payload = NULL;
    consentbook_wanted event;
    CHECK(test, consentbook_wanted_of(visitor, &unclean, &event));
    CHECK_EQ_MEM(test, &event, sizeof event, &clean, sizeof clean);
    CHECK(test, open_with(CONSENTBOOK_ON));
    (void)consentbook_bench_send(&unclean, consentbook_bench_t0);
    CHECK(test, evtest_output(&consentbook_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CONSENTBOOK_BENCH_ANSWERED);
    if (payload != NULL) CHECK_EQ_MEM(test, payload, head.len, &clean, sizeof clean);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
}

static void t_a_language_that_is_none_is_not_known_and_the_no_counts(ctest_t *test) {
    static const char *const unclean[] = {"BG", "b\0", "\0g", "b{", "`g", "{g", "b`"};
    for (uint32_t index = 0; index < sizeof unclean / sizeof unclean[0]; index++) send_unclean(test, unclean[index]);
}

CTEST_SUITE("consentbook_answer",
            {"nobody_answers_for_somebody_else", t_nobody_answers_for_somebody_else},
            {"a_content_out_of_range_is_no_request", t_a_content_out_of_range_is_no_request},
            {"the_spare_bytes_of_a_content_are_left_behind", t_the_spare_bytes_of_a_content_are_left_behind},
            {"one_number_in_two_classes_is_two_people", t_one_number_in_two_classes_is_two_people},
            {"each_refusal_says_why_and_is_counted", t_each_refusal_says_why_and_is_counted},
            {"the_view_shows_switch_answers_and_texts", t_the_view_shows_switch_answers_and_texts},
            {"a_yes_counts_in_each_language_of_one_version", t_a_yes_counts_in_each_language_of_one_version},
            {"a_language_that_is_none_is_not_known_and_the_no_counts", t_a_language_that_is_none_is_not_known_and_the_no_counts})
