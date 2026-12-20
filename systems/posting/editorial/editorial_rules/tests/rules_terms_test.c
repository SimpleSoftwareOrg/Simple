#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state state;

static uint8_t add_term(const char *text) {
    return rules_apply_term_add(&state, (const uint8_t *)text, strlen(text));
}

static uint8_t remove_term(const char *text) {
    return rules_apply_term_remove(&state, (const uint8_t *)text, strlen(text));
}

static void check_text(const char *text, rules_text_answer *answer) {
    rules_check_text(&state, (const uint8_t *)text, strlen(text), answer);
}

static void t_restricted_term_hit_reports_which_term(ctest_t *test) {
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, add_term("forbidden"), RULES_OK);
    CHECK_EQ_U64(test, add_term("banned"), RULES_OK);
    check_text("a BANNED word and forbidden later", &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_RESTRICTED_TERM);
    CHECK_EQ_U64(test, answer.match_offset, 2);
    CHECK_EQ_U64(test, answer.match_len, 6);
    CHECK_EQ_MEM(test, answer.term, answer.term_len, "banned", 6);
    CHECK_EQ_U64(test, rules_post_reject_reason(answer.reason), EDITORIAL_POST_REJECT_RESTRICTED_TERM);
}

static void t_whole_word_boundaries_skip_substrings(ctest_t *test) {
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, add_term("vip"), RULES_OK);
    check_text("vipper unvip vip1 _vip", &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    check_text("hello (VIP)!", &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.match_offset, 7);
    CHECK_EQ_MEM(test, answer.term, answer.term_len, "vip", 3);
}

static void t_cyrillic_case_insensitive_u0410_to_u044f(ctest_t *test) {
    static const uint8_t lower[] = {0xD0, 0xB0, 0xD0, 0xB1, 0xD0, 0xB2, 0xD1, 0x8F};
    static const uint8_t upper[] = {'(', 0xD0, 0x90, 0xD0, 0x91, 0xD0, 0x92, 0xD0, 0xAF, ')'};
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, lower, sizeof lower), RULES_OK);
    rules_check_text(&state, upper, sizeof upper, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_RESTRICTED_TERM);
    CHECK_EQ_U64(test, answer.match_offset, 1);
    CHECK_EQ_U64(test, answer.match_len, 8);
    CHECK_EQ_MEM(test, answer.term, answer.term_len, lower, sizeof lower);
}

static void t_cyrillic_outside_range_is_not_folded(ctest_t *test) {
    static const uint8_t upper_yo[] = {0xD0, 0x81};
    static const uint8_t lower_yo[] = {0xD1, 0x91};
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, lower_yo, sizeof lower_yo), RULES_OK);
    rules_check_text(&state, upper_yo, sizeof upper_yo, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
}

static void t_add_and_remove_terms_case_insensitive(ctest_t *test) {
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, add_term("Secret"), RULES_OK);
    CHECK_EQ_U64(test, add_term("SECRET"), RULES_REFUSE_DUPLICATE);
    CHECK_EQ_U64(test, remove_term("secret"), RULES_OK);
    CHECK_EQ_U64(test, remove_term("secret"), RULES_REFUSE_NOT_FOUND);
    check_text("a secret message", &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
}

static void t_invalid_utf8_refuses_without_reporting_term(ctest_t *test) {
    static const uint8_t overlong[] = {'b', 'a', 'd', ' ', 0xC0, 0xAF};
    static const uint8_t surrogate[] = {'b', 'a', 'd', ' ', 0xED, 0xA0, 0x80};
    static const uint8_t truncated[] = {'b', 'a', 'd', ' ', 0xE2, 0x82};
    static const uint8_t above_max[] = {'b', 'a', 'd', ' ', 0xF4, 0x90, 0x80, 0x80};
    rules_text_answer answer;
    rules_state_init(&state);
    CHECK_EQ_U64(test, add_term("bad"), RULES_OK);
    rules_check_text(&state, overlong, sizeof overlong, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, answer.term_len, 0);
    rules_check_text(&state, surrogate, sizeof surrogate, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, answer.term_len, 0);
    rules_check_text(&state, truncated, sizeof truncated, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, answer.term_len, 0);
    rules_check_text(&state, above_max, sizeof above_max, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, answer.term_len, 0);
}

static void t_invalid_term_inputs_refused(ctest_t *test) {
    static const uint8_t with_nul[] = {'a', 0, 'b'};
    static const uint8_t bad_utf8[] = {0xFF};
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, NULL, 0), RULES_REFUSE_BAD_TERM);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, with_nul, sizeof with_nul), RULES_REFUSE_BAD_TERM);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, bad_utf8, sizeof bad_utf8), RULES_REFUSE_INVALID_UTF8);
}

CTEST_SUITE("rules_terms",
            {"restricted_term_hit_reports_which_term", t_restricted_term_hit_reports_which_term},
            {"whole_word_boundaries_skip_substrings", t_whole_word_boundaries_skip_substrings},
            {"cyrillic_case_insensitive_u0410_to_u044f", t_cyrillic_case_insensitive_u0410_to_u044f},
            {"cyrillic_outside_range_is_not_folded", t_cyrillic_outside_range_is_not_folded},
            {"add_and_remove_terms_case_insensitive", t_add_and_remove_terms_case_insensitive},
            {"invalid_utf8_refuses_without_reporting_term", t_invalid_utf8_refuses_without_reporting_term},
            {"invalid_term_inputs_refused", t_invalid_term_inputs_refused})
