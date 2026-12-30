#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/message_number/message_number.h"

typedef struct number_row {
    const char *home;
    const char *message;
    const char *url;
    const char *kept;
    message_number_why why;
} number_row;

static const char NUMBER_CLOSED[] = "-1009998887776";
static const char NUMBER_OPEN[] = "@example_club";
static const char NUMBER_LONG_NAME[] = "@example_club_three";
static const char NUMBER_PAGE[] = "100000000001";
static const char NUMBER_FULL[] = "accounts/100001/locations/200002/localPosts/77-a";

static void number_check(ctest_t *test, message_number_service service, const number_row *row) {
    message_number_place place = {.service = service, .home = core_str_from_cstr(row->home)};
    message_number_given given = {core_str_from_cstr(row->message), core_str_from_cstr(row->url)};
    message_number kept;
    char text[MESSAGE_NUMBER_MAX + 1] = "";
    CHECK_EQ_U64(test, message_number_read(&place, &given, &kept), row->why);
    memcpy(text, message_number_text(&kept).ptr, message_number_text(&kept).len);
    CHECK_EQ_STR(test, text, row->kept);
}

static void t_number_of_a_bot_carries_its_chat(ctest_t *test) {
    static const number_row ROWS[] = {
        {NUMBER_CLOSED, "42", "", "-1009998887776:42", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "", "https://t.me/c/9998887776/42", "-1009998887776:42", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "", "https://t.me/c/9998887776/7/42", "-1009998887776:42", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "42", "https://t.me/c/9998887776/42", "-1009998887776:42", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "42", "https://t.me/example_club/42", "-1009998887776:42", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "", "", "", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "", "https://t.me/c/9998887776", "", MESSAGE_NUMBER_OK},
        {NUMBER_CLOSED, "", "https://t.me/c/9998887776/42?single", "", MESSAGE_NUMBER_OK},
        {NUMBER_OPEN, "42", "", "@example_club:42", MESSAGE_NUMBER_OK},
        {NUMBER_OPEN, "", "https://t.me/Example_Club/42", "@example_club:42", MESSAGE_NUMBER_OK},
        {NUMBER_OPEN, "123456789012345678", "", "@example_club:123456789012345678", MESSAGE_NUMBER_OK},
        {"", "42", "https://t.me/example_club/42", "42", MESSAGE_NUMBER_OK}};
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) number_check(test, MESSAGE_NUMBER_BOT, &ROWS[index]);
}

static void t_number_of_another_chat_is_refused(ctest_t *test) {
    static const number_row ROWS[] = {
        {NUMBER_CLOSED, "", "https://t.me/c/9998887777/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_CLOSED, "42", "https://t.me/c/9998887777/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_CLOSED, "42", "https://t.me/c/999888777/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_CLOSED, "42", "https://example.test/c/9998887776/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_OPEN, "", "https://t.me/example_clubs/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_OPEN, "42", "https://t.me/another_club/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {"-42", "42", "https://t.me/c/42/42", "", MESSAGE_NUMBER_ELSEWHERE},
        {"-100", "42", "https://t.me/c//42", "", MESSAGE_NUMBER_ELSEWHERE}};
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) number_check(test, MESSAGE_NUMBER_BOT, &ROWS[index]);
}

static void t_number_that_cannot_be_compared_is_asked_for(ctest_t *test) {
    static const number_row ROWS[] = {
        {NUMBER_CLOSED, "", "https://t.me/example_club/42", "-1009998887776:42", MESSAGE_NUMBER_ASK},
        {NUMBER_OPEN, "", "https://t.me/c/9998887776/42", "@example_club:42", MESSAGE_NUMBER_ASK}};
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) number_check(test, MESSAGE_NUMBER_BOT, &ROWS[index]);
}

static void t_number_of_a_bot_is_digits(ctest_t *test) {
    static const char *const BAD[] = {"0", "042", "-42", "4a", "1234567890123456789", "-1009998887776:42", "c/42"};
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        const number_row row = {NUMBER_CLOSED, BAD[index], "", "", MESSAGE_NUMBER_BAD};
        number_check(test, MESSAGE_NUMBER_BOT, &row);
    }
    number_check(test, MESSAGE_NUMBER_BOT, &(number_row){NUMBER_CLOSED, "42", "https://t.me/c/9998887776/43", "", MESSAGE_NUMBER_TWO});
}

static void t_number_of_a_feed_names_its_page(ctest_t *test) {
    static const number_row ROWS[] = {
        {NUMBER_PAGE, "100000000001_42", "", "100000000001_42", MESSAGE_NUMBER_OK},
        {"", "100000000001_42", "", "100000000001_42", MESSAGE_NUMBER_OK},
        {NUMBER_PAGE, "", "https://example.test/posts/42", "", MESSAGE_NUMBER_OK},
        {NUMBER_PAGE, "100000000002_42", "", "", MESSAGE_NUMBER_ELSEWHERE},
        {NUMBER_PAGE, "42", "", "", MESSAGE_NUMBER_BAD},
        {NUMBER_PAGE, "_42", "", "", MESSAGE_NUMBER_BAD},
        {NUMBER_PAGE, "100000000001_", "", "", MESSAGE_NUMBER_BAD},
        {NUMBER_PAGE, "100000000001_4_2", "", "", MESSAGE_NUMBER_BAD},
        {NUMBER_PAGE, "100000000001_4a", "", "", MESSAGE_NUMBER_BAD}};
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) number_check(test, MESSAGE_NUMBER_FEED, &ROWS[index]);
}

static void number_business(ctest_t *test, const char *message, const char *kept, message_number_why why) {
    message_number_place place = {.service = MESSAGE_NUMBER_BUSINESS, .home = core_str_from_cstr("100001"),
                                  .location = core_str_from_cstr("200002")};
    message_number_given given = {.message = core_str_from_cstr(message)};
    message_number got;
    CHECK_EQ_U64(test, message_number_read(&place, &given, &got), why);
    CHECK(test, core_str_eq(message_number_text(&got), core_str_from_cstr(kept)));
}

static void t_number_of_a_business_is_kept_short(ctest_t *test) {
    number_business(test, "77-a", "77-a", MESSAGE_NUMBER_OK);
    number_business(test, "", "", MESSAGE_NUMBER_OK);
    number_business(test, NUMBER_FULL, "77-a", MESSAGE_NUMBER_OK);
    number_business(test, "accounts/100001/locations/200003/localPosts/77-a", "", MESSAGE_NUMBER_ELSEWHERE);
    number_business(test, "accounts/100002/locations/200002/localPosts/77-a", "", MESSAGE_NUMBER_ELSEWHERE);
    number_business(test, "accounts/100001/locations/200002/localPosts/x/77-a", "", MESSAGE_NUMBER_ELSEWHERE);
    number_business(test, "accounts/100001/locations/200002/localPosts/", "", MESSAGE_NUMBER_BAD);
    number_business(test, "77:a", "", MESSAGE_NUMBER_BAD);
    number_business(test, ".", "", MESSAGE_NUMBER_BAD);
    number_business(test, "..", "", MESSAGE_NUMBER_BAD);
    number_business(test, "7.7", "", MESSAGE_NUMBER_BAD);
    number_business(test, "accounts/100001/locations/200002/localPosts/..", "", MESSAGE_NUMBER_BAD);
    number_business(test, "accounts/100001/locations/200002/localPosts/%2e%2e", "", MESSAGE_NUMBER_BAD);
    number_check(test, MESSAGE_NUMBER_BUSINESS, &(number_row){"", "77-a", "", "77-a", MESSAGE_NUMBER_OK});
    number_check(test, MESSAGE_NUMBER_BUSINESS, &(number_row){"100001", NUMBER_FULL, "", "77-a", MESSAGE_NUMBER_ASK});
}

static void t_number_of_no_service_or_no_place_is_not_kept(ctest_t *test) {
    message_number_place place = {.service = MESSAGE_NUMBER_FEED, .is_unknown = 1};
    message_number_given given = {.message = core_str_from_cstr("100000000001_42")};
    message_number got;
    number_check(test, MESSAGE_NUMBER_NONE, &(number_row){NUMBER_PAGE, "42", "https://example.test/42", "", MESSAGE_NUMBER_OK});
    CHECK_EQ_U64(test, message_number_read(&place, &given, &got), MESSAGE_NUMBER_OK);
    CHECK_EQ_U64(test, message_number_text(&got).len, 0);
}

static void t_number_too_long_is_refused(ctest_t *test) {
    static const number_row BOT[] = {
        {NUMBER_CLOSED, "123456789012345678", "", "-1009998887776:123456789012345678", MESSAGE_NUMBER_OK},
        {NUMBER_LONG_NAME, "1234567890123456", "", "@example_club_three:1234567890123456", MESSAGE_NUMBER_OK},
        {NUMBER_LONG_NAME, "12345678901234567", "", "", MESSAGE_NUMBER_BAD},
        {NUMBER_LONG_NAME, "", "https://t.me/example_club_three/12345678901234567", "", MESSAGE_NUMBER_BAD}};
    static const number_row FEED[] = {
        {"", "100000000000001_100000000000000042", "", "100000000000001_100000000000000042", MESSAGE_NUMBER_OK},
        {"", "1000000000000001_1000000000000000042", "", "1000000000000001_1000000000000000042", MESSAGE_NUMBER_OK},
        {"", "1000000000000001_10000000000000000042", "", "", MESSAGE_NUMBER_BAD}};
    static const number_row BUSINESS[] = {
        {"", "abcdefghijklmnopqrstuvwxyz0123456789", "", "abcdefghijklmnopqrstuvwxyz0123456789", MESSAGE_NUMBER_OK},
        {"", "abcdefghijklmnopqrstuvwxyz0123456789-", "", "", MESSAGE_NUMBER_BAD}};
    for (size_t index = 0; index < sizeof BOT / sizeof BOT[0]; index++) number_check(test, MESSAGE_NUMBER_BOT, &BOT[index]);
    for (size_t index = 0; index < sizeof FEED / sizeof FEED[0]; index++) number_check(test, MESSAGE_NUMBER_FEED, &FEED[index]);
    for (size_t index = 0; index < sizeof BUSINESS / sizeof BUSINESS[0]; index++) number_check(test, MESSAGE_NUMBER_BUSINESS, &BUSINESS[index]);
}

static void number_keep(ctest_t *test, const char *number, bool fits) {
    message_number kept = {.text = "9", .len = 1u};
    CHECK_EQ_U64(test, message_number_keep(core_str_from_cstr(number), &kept), fits);
    CHECK(test, core_str_eq(message_number_text(&kept), core_str_from_cstr(fits ? number : "")));
}

static void t_number_is_kept_whole_or_not_at_all(ctest_t *test) {
    message_number kept = {.text = "9", .len = 1u};
    CHECK_EQ_U64(test, MESSAGE_NUMBER_MAX, 36);
    number_keep(test, NUMBER_CLOSED, true);
    number_keep(test, "1000000000000001_1000000000000000042", true);
    number_keep(test, "1000000000000001_10000000000000000042", false);
    number_keep(test, NUMBER_FULL, false);
    number_keep(test, "", true);
    CHECK(test, message_number_keep((core_str_t){NULL, 0}, &kept));
    CHECK_EQ_U64(test, message_number_text(&kept).len, 0);
}

static bool number_same(const char *left, const char *right, bool one_place) {
    bool there = message_number_same(core_str_from_cstr(left), core_str_from_cstr(right), one_place);
    return there && message_number_same(core_str_from_cstr(right), core_str_from_cstr(left), one_place);
}

typedef struct number_pair {
    const char *left;
    const char *right;
    bool one_place;
    bool is_same;
} number_pair;

static void t_number_and_chat_are_compared_together(ctest_t *test) {
    static const number_pair PAIRS[] = {{"-1009998887776:42", "-1009998887776:42", true, true},
                                        {"-1009998887776:42", "-1009998887777:42", true, false},
                                        {"-1009998887776:42", "-1009998887776:43", true, false},
                                        {"42", "-1009998887776:42", true, true},
                                        {"@example_club:42", "-1009998887776:42", true, true},
                                        {"77-a", NUMBER_FULL, true, true},
                                        {"-1009998887776:42", "-1009998887776:42", false, true},
                                        {"100000000001_42", "100000000001_42", false, true},
                                        {"42", "42", false, false},
                                        {"42", "-1009998887776:42", false, false},
                                        {"", "", true, false}};
    for (size_t index = 0; index < sizeof PAIRS / sizeof PAIRS[0]; index++) {
        const number_pair *pair = &PAIRS[index];
        CHECK_EQ_U64(test, number_same(pair->left, pair->right, pair->one_place), pair->is_same);
    }
}

static void t_number_is_shown_without_its_chat(ctest_t *test) {
    CHECK(test, core_str_eq(message_number_shown(core_str_from_cstr("-1009998887776:42")), core_str_from_cstr("42")));
    CHECK(test, core_str_eq(message_number_shown(core_str_from_cstr(NUMBER_FULL)), core_str_from_cstr("77-a")));
    CHECK(test, core_str_eq(message_number_shown(core_str_from_cstr("42")), core_str_from_cstr("42")));
    CHECK(test, core_str_eq(message_number_home(core_str_from_cstr("-1009998887776:42")), core_str_from_cstr(NUMBER_CLOSED)));
    CHECK_EQ_U64(test, message_number_home(core_str_from_cstr("42")).len, 0);
}

CTEST_SUITE("message_number",
            {"of_a_bot_carries_its_chat", t_number_of_a_bot_carries_its_chat},
            {"of_another_chat_is_refused", t_number_of_another_chat_is_refused},
            {"that_cannot_be_compared_is_asked_for", t_number_that_cannot_be_compared_is_asked_for},
            {"of_a_bot_is_digits", t_number_of_a_bot_is_digits},
            {"of_a_feed_names_its_page", t_number_of_a_feed_names_its_page},
            {"of_a_business_is_kept_short", t_number_of_a_business_is_kept_short},
            {"of_no_service_or_no_place_is_not_kept", t_number_of_no_service_or_no_place_is_not_kept},
            {"too_long_is_refused", t_number_too_long_is_refused},
            {"is_kept_whole_or_not_at_all", t_number_is_kept_whole_or_not_at_all},
            {"and_chat_are_compared_together", t_number_and_chat_are_compared_together},
            {"is_shown_without_its_chat", t_number_is_shown_without_its_chat})
