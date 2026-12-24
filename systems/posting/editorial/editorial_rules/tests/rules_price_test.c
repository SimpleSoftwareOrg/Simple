#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state state;

static void check_price(const char *text, rules_text_answer *answer) {
    rules_check_prices((const uint8_t *)text, strlen(text), answer);
}

static void t_euro_sign_matches_both_sides(ctest_t *test) {
    static const uint8_t before[] = {'e', 'n', 't', 'r', 'y', ' ', 0xE2, 0x82, 0xAC, '1', '5'};
    static const uint8_t after[] = {'1', '9', ',', '9', '9', ' ', 0xE2, 0x82, 0xAC};
    static const uint8_t tight[] = {'1', '0', 0xE2, 0x82, 0xAC};
    rules_text_answer answer;
    rules_check_prices(before, sizeof before, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    CHECK_EQ_U64(test, answer.match_offset, 6);
    rules_check_prices(after, sizeof after, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    rules_check_prices(tight, sizeof tight, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
}

static void t_eur_and_bgn_match_both_sides_case_insensitive(ctest_t *test) {
    rules_text_answer answer;
    check_price("ticket 12 EUR", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    check_price("eur 25.50", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    check_price("30BGN now", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    check_price("bgn15.00", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
}

static void t_lev_latin_and_cyrillic_match(ctest_t *test) {
    static const uint8_t cyr_after[] = {'2', '0', ' ', 0xD0, 0xBB, 0xD0, 0xB2, '.'};
    static const uint8_t cyr_before[] = {0xD0, 0x9B, 0xD0, 0x92, ' ', '1', '5'};
    rules_text_answer answer;
    check_price("20 lv.", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    check_price("LV 10", &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    rules_check_prices(cyr_after, sizeof cyr_after, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    rules_check_prices(cyr_before, sizeof cyr_before, &answer);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
}

static void t_dollars_and_whole_price_marks_are_prices(ctest_t *test) {
    static const char *const prices[] = {"US$20", "US$ 20", "us$20 at the door", "20 US$", "20.- \xd0\xbb\xd0\xb2",
        "20,- \xd0\xbb\xd0\xb2.", "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xb0", "20 USD", "USD 20", "1 dollar", "20 dollars",
        "1 \xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80", "20 \xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80\xd0\xb0",
        "20 \xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80\xd0\xb8", "1 euro", "20 euros"};
    rules_text_answer answer;
    for (size_t index = 0; index < sizeof prices / sizeof prices[0]; index++) {
        check_price(prices[index], &answer);
        CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    }
}

static void t_near_misses_of_a_price_pass(ctest_t *test) {
    static const char *const texts[] = {"we take USD", "20 \xd0\xb4\xd1\x83\xd1\x88\xd0\xb8", "doors 22:00",
        "7 Ivan Vazov Street", "Euro Party", "Dollar night", "20 dollarwise", "bring 20 - maybe more", "US$ only"};
    rules_text_answer answer;
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        check_price(texts[index], &answer);
        CHECK_EQ_U64(test, answer.allowed, 1);
    }
}

static void t_ordinary_words_and_numbers_are_allowed(ctest_t *test) {
    rules_text_answer answer;
    check_price("Europe tour on 2026-05-01 at 19:30", &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    check_price("euro10 fooEUR10 20lvx 50% 10 people", &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    check_price("I have 10. EUR is nice", &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
}

static void t_channel_price_flag_controls_check(ctest_t *test) {
    rules_cadence_set allow_prices = {.channel = 1, .max_per_day = 2, .forbid_prices = 0};
    rules_cadence_set block_prices = {.channel = 2, .max_per_day = 2, .forbid_prices = 1};
    rules_text_answer answer;
    const uint8_t sample[] = {'o', 'n', 'l', 'y', ' ', '1', '0', ' ', 'E', 'U', 'R'};
    rules_post_text_req req_allow = {.bytes = sample, .length = sizeof sample, .channel = 1};
    rules_post_text_req req_block = {.bytes = sample, .length = sizeof sample, .channel = 2};
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_cadence(&state, &allow_prices), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&state, &block_prices), RULES_OK);
    rules_check_post_text(&state, &req_allow, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    rules_check_post_text(&state, &req_block, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
}

static void t_invalid_utf8_refused_in_price_check(ctest_t *test) {
    static const uint8_t bad[] = {'1', '0', ' ', 'E', 'U', 'R', ' ', 0x80};
    rules_text_answer answer;
    rules_check_prices(bad, sizeof bad, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_INVALID_UTF8);
}

static void t_a_number_beside_every_written_currency_is_a_price(ctest_t *test) {
    static const char *const priced[] = {
        "20 euro", "20 euros", "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe", "20 \xd0\xbb\xd0\xb5\xd0\xb2\xd0\xb0", "1 \xd0\xbb\xd0\xb5\xd0\xb2",
        "20 $", "$20", "$ 20", "20$", "euro 20", "20\n\xe2\x82\xac", "20\xe2\x80\x89\xe2\x82\xac", "20\xe2\x80\xaf\xe2\x82\xac",
        "20\xe2\x80\x8b\xe2\x82\xac", "20  EUR", "20\r\nEUR", "\xe2\x82\xac\n20", "20 E\xe2\x80\x8bUR", "20\xc2\xa0lv.",
        "10 EURO", "10 Euros"};
    for (size_t index = 0u; index < sizeof priced / sizeof priced[0]; index++) {
        rules_text_answer answer;
        check_price(priced[index], &answer);
        CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_PRICE);
    }
}

static void t_ordinary_texts_are_not_prices(ctest_t *test) {
    static const char *const free_of_price[] = {
        "20 May", "Doors 21:30, 24.12.2026", "12 Example Street, floor 3", "call +359 88 123 4567", "5 floors", "3 floors, 2 bars",
        "only the $ sign", "Euro night with 2 DJs", "20 europeans", "20 levels", "euro10", "the 90s", "18+", "2 000 guests",
        "100% fun", "\xd0\xbe\xd1\x82 22 \xd1\x87\xd0\xb0\xd1\x81\xd0\xb0", "5 \xd0\xbb\xd0\xb5\xd0\xb2\xd0\xb5\xd0\xbb\xd0\xb0",
        "Entry 20\342\200\257000 fans"};
    for (size_t index = 0u; index < sizeof free_of_price / sizeof free_of_price[0]; index++) {
        rules_text_answer answer;
        check_price(free_of_price[index], &answer);
        CHECK_EQ_U64(test, answer.allowed, 1u);
    }
}

CTEST_SUITE("rules_price",
            {"euro_sign_matches_both_sides", t_euro_sign_matches_both_sides},
            {"eur_and_bgn_match_both_sides_case_insensitive", t_eur_and_bgn_match_both_sides_case_insensitive},
            {"lev_latin_and_cyrillic_match", t_lev_latin_and_cyrillic_match},
            {"ordinary_words_and_numbers_are_allowed", t_ordinary_words_and_numbers_are_allowed},
            {"channel_price_flag_controls_check", t_channel_price_flag_controls_check},
            {"invalid_utf8_refused_in_price_check", t_invalid_utf8_refused_in_price_check},
            {"a_number_beside_every_written_currency_is_a_price", t_a_number_beside_every_written_currency_is_a_price},
            {"ordinary_texts_are_not_prices", t_ordinary_texts_are_not_prices},
            {"dollars_and_whole_price_marks_are_prices", t_dollars_and_whole_price_marks_are_prices},
            {"near_misses_of_a_price_pass", t_near_misses_of_a_price_pass})
