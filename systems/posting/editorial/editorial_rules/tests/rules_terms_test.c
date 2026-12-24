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

static rules_state narrow_state;

static bool narrow_passes(ctest_t *test, const char *text) {
    rules_text_answer answer;
    rules_state_init(&narrow_state);
    CHECK_EQ_U64(test, rules_apply_term_add(&narrow_state, (const uint8_t *)"casino", 6), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_term_add(&narrow_state, (const uint8_t *)"free drinks", 11), RULES_OK);
    rules_check_text(&narrow_state, (const uint8_t *)text, strlen(text), &answer);
    return answer.allowed == 1u;
}

static void t_a_term_split_by_narrow_spaces_is_found(ctest_t *test) {
    CHECK(test, !narrow_passes(test, "a ca\xe2\x80\x89sino night"));
    CHECK(test, !narrow_passes(test, "a ca\xe2\x80\xafsino night"));
    CHECK(test, !narrow_passes(test, "free\xe2\x80\x89""drinks"));
    CHECK(test, !narrow_passes(test, "free\xe2\x80\xaf""drinks"));
    CHECK(test, !narrow_passes(test, "free\xc2\xa0""drinks"));
}

static void t_a_term_split_by_runs_of_blanks_or_hidden_signs_is_found(ctest_t *test) {
    CHECK(test, !narrow_passes(test, "free  drinks"));
    CHECK(test, !narrow_passes(test, "free\ndrinks"));
    CHECK(test, !narrow_passes(test, "free \t \r\n drinks"));
    CHECK(test, !narrow_passes(test, "free\xe2\x80\x8b""drinks"));
    CHECK(test, !narrow_passes(test, "free\xe2\xa0\x80""drinks"));
    CHECK(test, !narrow_passes(test, "ca\xe2\x80\x8b""sino"));
    CHECK(test, !narrow_passes(test, "ca\xc2\xad""sino"));
}

static void t_a_term_beside_a_hidden_or_narrow_blank_is_found(ctest_t *test) {
    CHECK(test, !narrow_passes(test, "ca\xe2\x80\x85""s\xe2\x80\x86i\xe2\x80\x88no"));
    CHECK(test, !narrow_passes(test, "x\xe2\x80\x89""casino"));
    CHECK(test, !narrow_passes(test, "casino\xe2\x80\x8bx"));
}

static void t_a_term_kept_with_other_blanks_is_read_the_same_way(ctest_t *test) {
    rules_text_answer answer;
    rules_state_init(&narrow_state);
    CHECK_EQ_U64(test, rules_apply_term_add(&narrow_state, (const uint8_t *)"happy\xc2\xa0""hour", 11), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_term_add(&narrow_state, (const uint8_t *)"open  bar", 9), RULES_OK);
    rules_check_text(&narrow_state, (const uint8_t *)"happy hour", 10, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_RESTRICTED_TERM);
    rules_check_text(&narrow_state, (const uint8_t *)"open bar", 8, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_RESTRICTED_TERM);
    rules_check_text(&narrow_state, (const uint8_t *)"openbar", 7, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1u);
}

static void t_words_a_wide_blank_apart_are_two_words(ctest_t *test) {
    CHECK(test, narrow_passes(test, "ca sino"));
    CHECK(test, narrow_passes(test, "ca\nsino"));
    CHECK(test, narrow_passes(test, "ca\xc2\xa0sino"));
    CHECK(test, narrow_passes(test, "freedrinks"));
    CHECK(test, narrow_passes(test, "free\xe2\x80\x8b""drinksx"));
}

static uint32_t narrow_random(uint32_t *seed) {
    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16;
}

static size_t narrow_text(uint32_t *seed, char *text) {
    static const char *const parts[] = {"casino", "free", "drinks", "x", " ", "  ", "\n", "\xc2\xa0", "\xe2\x80\x89",
                                        "\xe2\x80\x8b", "-", "ca", "sino"};
    size_t used = 0;
    const uint32_t count = 1u + narrow_random(seed) % 6u;
    for (uint32_t part = 0u; part < count; part++) {
        const char *piece = parts[narrow_random(seed) % (sizeof parts / sizeof parts[0])];
        memcpy(text + used, piece, strlen(piece));
        used += strlen(piece);
    }
    text[used] = '\0';
    return used;
}

static bool narrow_word_byte(char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool narrow_old_found(const char *text, const char *term) {
    for (const char *found = strstr(text, term); found != NULL; found = strstr(found + 1, term)) {
        if (found != text && narrow_word_byte(found[-1])) continue;
        if (!narrow_word_byte(found[strlen(term)])) return true;
    }
    return false;
}

static void t_nothing_the_exact_reading_refused_passes(ctest_t *test) {
    char text[128];
    uint32_t seed = 7u;
    uint32_t missed = 0u;
    uint32_t judged = 0u;
    for (uint32_t round = 0u; round < 4000u; round++) {
        (void)narrow_text(&seed, text);
        if (!narrow_old_found(text, "casino") && !narrow_old_found(text, "free drinks")) continue;
        judged += 1u;
        missed += narrow_passes(test, text) ? 1u : 0u;
    }
    CHECK(test, judged > 500u);
    CHECK_EQ_U64(test, missed, 0u);
}

static void t_an_ordinary_text_with_narrow_spaces_is_accepted(ctest_t *test) {
    CHECK(test, narrow_passes(test, "Entr\xc3\xa9""e 12\xe2\x80\xaf""000 \xc2\xab\xe2\x80\xaf""Nuit\xe2\x80\xaf\xc2\xbb\xe2\x80\x89!"));
    CHECK(test, narrow_passes(test, "cas\xe2\x80\xaf""in the free\xe2\x80\x89""dr"));
}

CTEST_SUITE("rules_terms",
            {"restricted_term_hit_reports_which_term", t_restricted_term_hit_reports_which_term},
            {"whole_word_boundaries_skip_substrings", t_whole_word_boundaries_skip_substrings},
            {"cyrillic_case_insensitive_u0410_to_u044f", t_cyrillic_case_insensitive_u0410_to_u044f},
            {"cyrillic_outside_range_is_not_folded", t_cyrillic_outside_range_is_not_folded},
            {"add_and_remove_terms_case_insensitive", t_add_and_remove_terms_case_insensitive},
            {"invalid_utf8_refuses_without_reporting_term", t_invalid_utf8_refuses_without_reporting_term},
            {"invalid_term_inputs_refused", t_invalid_term_inputs_refused},
            {"a_term_split_by_narrow_spaces_is_found", t_a_term_split_by_narrow_spaces_is_found},
            {"an_ordinary_text_with_narrow_spaces_is_accepted", t_an_ordinary_text_with_narrow_spaces_is_accepted},
            {"a_term_beside_a_hidden_or_narrow_blank_is_found", t_a_term_beside_a_hidden_or_narrow_blank_is_found},
            {"a_term_split_by_runs_of_blanks_or_hidden_signs_is_found", t_a_term_split_by_runs_of_blanks_or_hidden_signs_is_found},
            {"a_term_kept_with_other_blanks_is_read_the_same_way", t_a_term_kept_with_other_blanks_is_read_the_same_way},
            {"words_a_wide_blank_apart_are_two_words", t_words_a_wide_blank_apart_are_two_words},
            {"nothing_the_exact_reading_refused_passes", t_nothing_the_exact_reading_refused_passes})
