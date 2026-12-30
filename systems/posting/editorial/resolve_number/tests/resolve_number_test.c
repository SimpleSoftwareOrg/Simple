#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_number/resolve_number.h"

static const message_number_place NUM_CHAT = {.home = {"-1009998887776", 14u}, .service = MESSAGE_NUMBER_BOT};

static core_str_t num_text(const char *text) { return (core_str_t){text, strlen(text)}; }

static resolve_words_no num_send(message_number_service service, const char *message, message_number *dest) {
    resolve_number_wish wish = {.place = {.home = {"100000000001", 12u}, .service = service}, .given = {.message = num_text(message)}};
    if (service == MESSAGE_NUMBER_BOT) wish.place = NUM_CHAT;
    return resolve_number_of_send(&wish, dest);
}

static resolve_words_no num_edit(const char *known, const char *message, const char *url, message_number *dest) {
    resolve_number_wish wish = {.place = NUM_CHAT, .given = {num_text(message), num_text(url)}};
    return resolve_number_of_edit(&wish, num_text(known), dest);
}

static void check_num(ctest_t *test, const message_number *number, const char *text) {
    CHECK_EQ_U64(test, message_number_text(number).len, strlen(text));
    CHECK(test, memcmp(number->text, text, strlen(text)) == 0);
}

static void t_num_a_send_takes_the_number_with_its_chat(ctest_t *test) {
    message_number number;
    CHECK_EQ_U64(test, num_send(MESSAGE_NUMBER_BOT, "42", &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887776:42");
}

static void t_num_a_refusal_has_the_words_of_its_service(ctest_t *test) {
    message_number number;
    resolve_number_wish other = {.place = NUM_CHAT, .given = {.url = num_text("https://t.me/c/9998887777/42")}};
    CHECK_EQ_U64(test, num_send(MESSAGE_NUMBER_BOT, "4a", &number), RESOLVE_WORDS_NO_NUMBER);
    CHECK_EQ_U64(test, num_send(MESSAGE_NUMBER_FEED, "4a", &number), RESOLVE_WORDS_NO_FEED_NUMBER);
    CHECK_EQ_U64(test, num_send(MESSAGE_NUMBER_BUSINESS, "77:a", &number), RESOLVE_WORDS_NO_BUSINESS_NUMBER);
    CHECK_EQ_U64(test, resolve_number_of_send(&other, &number), RESOLVE_WORDS_NO_ELSEWHERE);
    other.given.url = num_text("https://t.me/example/42");
    CHECK_EQ_U64(test, resolve_number_of_send(&other, &number), RESOLVE_WORDS_NO_COMPARE);
}

static void t_num_an_edit_keeps_the_known_number(ctest_t *test) {
    message_number number;
    CHECK_EQ_U64(test, num_edit("-1009998887777:42", "", "", &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887777:42");
    CHECK_EQ_U64(test, num_edit("-1009998887777:42", "42", "", &number), RESOLVE_WORDS_NO_CLEAR);
    CHECK_EQ_U64(test, num_edit("-1009998887777:42", "", "https://t.me/example/42", &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887777:42");
    CHECK_EQ_U64(test, num_edit("-1009998887777:42", "43", "", &number), RESOLVE_WORDS_NO_KNOWN);
    CHECK_EQ_U64(test, num_edit("-1009998887777:42", "", "https://t.me/c/9998887776/42", &number), RESOLVE_WORDS_NO_KNOWN);
}

static void t_num_an_edit_compares_even_when_its_place_is_unknown(ctest_t *test) {
    resolve_number_wish wish = {.place = {.service = MESSAGE_NUMBER_BOT, .is_unknown = 1u}, .given = {.message = num_text("43")}};
    message_number number;
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_KNOWN);
    wish.given.message = num_text("42");
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887777:42");
}

static void t_num_an_edit_without_a_known_number_takes_none(ctest_t *test) {
    message_number number = {.text = "9", .len = 1u};
    CHECK_EQ_U64(test, num_edit("", "42", "", &number), RESOLVE_WORDS_NO_KNOWN);
    CHECK_EQ_U64(test, number.len, 0);
    CHECK_EQ_U64(test, num_edit("", "", "https://t.me/c/9998887776/42", &number), RESOLVE_WORDS_NO_KNOWN);
    CHECK_EQ_U64(test, num_edit("", "", "", &number), RESOLVE_WORDS_NO_CLEAR);
    CHECK_EQ_U64(test, number.len, 0);
}

static void t_num_a_corrected_edit_takes_another_number(ctest_t *test) {
    resolve_number_wish wish = {.place = NUM_CHAT, .given = {.message = num_text("43")}, .is_corrected = 1u};
    message_number number;
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887777:43");
    wish.given.message = num_text("42");
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, "-1009998887777:42");
    wish.given.message = num_text("4a");
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_NUMBER);
    wish.given.message = num_text("");
    wish.given.url = num_text("https://t.me/c/9998887776/42");
    CHECK_EQ_U64(test, resolve_number_of_edit(&wish, num_text("-1009998887777:42"), &number), RESOLVE_WORDS_NO_ELSEWHERE);
}

static resolve_words_no num_feed_edit(const char *known, const char *message, message_number *dest) {
    resolve_number_wish wish = {.place = {.service = MESSAGE_NUMBER_FEED}, .given = {.message = num_text(message)}};
    return resolve_number_of_edit(&wish, num_text(known), dest);
}

static void t_num_a_long_number_is_kept_whole_or_refused(ctest_t *test) {
    static const char FEED[] = "100000000000001_100000000000000042";
    static const char LONGER[] = "1000000000000001_10000000000000000042";
    message_number number;
    CHECK_EQ_U64(test, num_feed_edit(FEED, "", &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, FEED);
    CHECK_EQ_U64(test, num_feed_edit(FEED, FEED, &number), RESOLVE_WORDS_NO_CLEAR);
    check_num(test, &number, FEED);
    CHECK_EQ_U64(test, num_feed_edit(LONGER, "", &number), RESOLVE_WORDS_NO_FEED_NUMBER);
    CHECK_EQ_U64(test, number.len, 0);
    CHECK_EQ_U64(test, num_send(MESSAGE_NUMBER_BUSINESS, "abcdefghijklmnopqrstuvwxyz0123456789-", &number), RESOLVE_WORDS_NO_BUSINESS_NUMBER);
}

CTEST_SUITE("resolve_number",
            {"a_send_takes_the_number_with_its_chat", t_num_a_send_takes_the_number_with_its_chat},
            {"a_refusal_has_the_words_of_its_service", t_num_a_refusal_has_the_words_of_its_service},
            {"an_edit_keeps_the_known_number", t_num_an_edit_keeps_the_known_number},
            {"an_edit_compares_even_when_its_place_is_unknown", t_num_an_edit_compares_even_when_its_place_is_unknown},
            {"an_edit_without_a_known_number_takes_none", t_num_an_edit_without_a_known_number_takes_none},
            {"a_corrected_edit_takes_another_number", t_num_a_corrected_edit_takes_another_number},
            {"a_long_number_is_kept_whole_or_refused", t_num_a_long_number_is_kept_whole_or_refused})
