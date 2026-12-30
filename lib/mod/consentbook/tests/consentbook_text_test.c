#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, SECOND = CONSENTBOOK_BENCH_SECOND_TEXT, BOTH = CONSENTBOOK_USE_AND_TAPS };

static const consentbook_person *const visitor = &consentbook_bench_visitor;

static bool answer_then_new_text(uint8_t answer, uint8_t word) {
    const consentbook_settings before = consentbook_bench_settings(word, FIRST);
    const consentbook_settings after = consentbook_bench_settings(word, SECOND);
    return consentbook_bench_open(&before) && consentbook_bench_say(visitor, BOTH, answer, FIRST) == CONSENTBOOK_TAKEN &&
           consentbook_bench_restart(&after);
}

static void t_a_yes_to_an_old_text_is_no_yes(ctest_t *test) {
    const consentbook_settings first_again = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, answer_then_new_text(CONSENTBOOK_YES, CONSENTBOOK_ASK));
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TEXT_NOT_IN_FORCE);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, CONSENTBOOK_USE, CONSENTBOOK_YES, SECOND), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_ASK);
    CHECK(test, consentbook_bench_restart(&first_again));
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_ON);
    CHECK(test, answer_then_new_text(CONSENTBOOK_YES, CONSENTBOOK_ON));
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_ON);
}

static void t_a_no_holds_over_a_new_text(ctest_t *test) {
    for (uint8_t word = CONSENTBOOK_ASK; word <= CONSENTBOOK_ON; word++) {
        CHECK(test, answer_then_new_text(CONSENTBOOK_NO, word));
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
    }
}

static void t_a_no_from_an_old_window_counts(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ON, SECOND);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, CONSENTBOOK_USE, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, CONSENTBOOK_TAPS, CONSENTBOOK_NO, 0), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
}

static void t_without_a_text_in_force_there_is_no_yes(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, 0);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, 0), CONSENTBOOK_TEXT_NOT_IN_FORCE);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ASK);
}

static void t_every_byte_of_the_text_counts(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    for (uint32_t place = 0; place < CONSENTBOOK_DIGEST_BYTES; place++) {
        consentbook_wanted event = consentbook_bench_asked(visitor, BOTH, CONSENTBOOK_YES, FIRST);
        event.text[place] = SECOND;
        CHECK_EQ_U64(test, consentbook_bench_send(&event, consentbook_bench_t0), CONSENTBOOK_TEXT_NOT_IN_FORCE);
    }
}

static void expect_texts_logged(ctest_t *test, const consentbook_settings *settings) {
    CHECK(test, consentbook_bench_restart(settings));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), CONSENTBOOK_CLASSES);
    for (uint8_t person_class = CONSENTBOOK_STAFF; person_class <= CONSENTBOOK_GUEST; person_class++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        consentbook_switched event;
        CHECK(test, evtest_output(&consentbook_bench_kit()->bench, person_class - 1u, &head, &payload));
        if (payload == NULL || head.len != sizeof event) return;
        memcpy(&event, payload, sizeof event);
        CHECK_EQ_U64(test, head.kind, CONSENTBOOK_BENCH_SWITCHED);
        CHECK_EQ_U64(test, event.person_class, person_class);
        CHECK_EQ_MEM(test, event.text, sizeof event.text, settings->text, sizeof settings->text);
        CHECK_EQ_I64(test, memcmp(&event, &consentbook_bench_book()->switched[person_class - 1], sizeof event), 0);
    }
    CHECK(test, consentbook_bench_restart(settings));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), 0);
}

static void t_the_log_shows_each_text_also_when_an_old_one_comes_back(ctest_t *test) {
    for (uint8_t word = CONSENTBOOK_OFF; word <= CONSENTBOOK_ON; word++) {
        const consentbook_settings first = consentbook_bench_settings(word, FIRST);
        const consentbook_settings second = consentbook_bench_settings(word, SECOND);
        consentbook_settings last_byte = first;
        last_byte.text[CONSENTBOOK_DIGEST_BYTES - 1]++;
        CHECK(test, consentbook_bench_open(&first));
        CHECK_EQ_U64(test, consentbook_bench_switched(), CONSENTBOOK_CLASSES);
        expect_texts_logged(test, &second);
        expect_texts_logged(test, &first);
        expect_texts_logged(test, &last_byte);
    }
}

CTEST_SUITE("consentbook_text",
            {"a_yes_to_an_old_text_is_no_yes", t_a_yes_to_an_old_text_is_no_yes},
            {"a_no_holds_over_a_new_text", t_a_no_holds_over_a_new_text},
            {"a_no_from_an_old_window_counts", t_a_no_from_an_old_window_counts},
            {"without_a_text_in_force_there_is_no_yes", t_without_a_text_in_force_there_is_no_yes},
            {"every_byte_of_the_text_counts", t_every_byte_of_the_text_counts},
            {"the_log_shows_each_text_also_when_an_old_one_comes_back", t_the_log_shows_each_text_also_when_an_old_one_comes_back})
