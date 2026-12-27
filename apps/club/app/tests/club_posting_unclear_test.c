#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

enum { CLUB_UNCLEAR_DUE_S = 600, CLUB_UNCLEAR_WAIT_S = 900, CLUB_UNCLEAR_ARGS = 320 };

static char club_unclear_post[CLUB_LIFE_POST_CHARS];
static char club_unclear_pub[CLUB_LIFE_POST_CHARS];

static bool club_unclear_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static void club_unclear_lose(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_compose("unclear-test", CLUB_LIFE_DAY_S, club_unclear_post));
    CHECK(test, club_life_approve(club_unclear_post));
    CHECK(test, club_life_schedule(club_unclear_post, CLUB_UNCLEAR_DUE_S));
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
}

static void club_unclear_find_pub(ctest_t *test) {
    const char *row;
    CHECK(test, club_life_show(club_unclear_post) && club_unclear_says("state=waits_person action=resolve"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "action=resolve pub_id="));
    CHECK(test, club_life_told("\"action\":\"waiting\"", "state=waits_person action=resolve"));
    row = strstr(club_life_reply(), "pub ");
    memset(club_unclear_pub, 0, sizeof club_unclear_pub);
    if (row != NULL && strlen(row) > sizeof club_unclear_pub + 4u) {
        memcpy(club_unclear_pub, row + 4, sizeof club_unclear_pub - 1u);
    }
}

static bool club_unclear_resolve(const char *more) {
    char arguments[CLUB_UNCLEAR_ARGS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\"%s", club_unclear_pub, more);
    return club_life_call("posting", arguments);
}

static bool club_unclear_edit(void) {
    char arguments[CLUB_UNCLEAR_ARGS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"A better message\"",
                   club_unclear_post);
    return club_life_call("posting", arguments);
}

static void club_unclear_t_a_changed_text_never_makes_a_second_message(ctest_t *test) {
    club_unclear_lose(test);
    CHECK(test, club_life_withdraw(club_unclear_post));
    CHECK(test, !club_unclear_edit());
    CHECK(test, club_unclear_says("may already be online"));
    CHECK(test, club_unclear_says("call resolve with pub_id="));
    (void)club_life_approve(club_unclear_post);
    (void)club_life_schedule(club_unclear_post, CLUB_UNCLEAR_DUE_S);
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
}

static void club_unclear_t_a_withdrawal_says_that_the_message_may_be_online(ctest_t *test) {
    club_unclear_lose(test);
    CHECK(test, club_life_withdraw(club_unclear_post));
    CHECK(test, club_unclear_says("may already be online"));
    CHECK(test, club_unclear_says("call resolve with pub_id="));
    CHECK_EQ_U64(test, club_life_telegram.deletes, 0u);
    club_unclear_find_pub(test);
    CHECK(test, club_life_told("\"action\":\"alerts\"", " action=resolve pub_id="));
}

static bool club_unclear_names_the_pub(void) {
    char call[CLUB_UNCLEAR_ARGS];
    (void)snprintf(call, sizeof call, "call resolve with pub_id=%s and outcome \\\"not_online\\\"", club_unclear_pub);
    return club_unclear_says(call);
}

static void club_unclear_deleted_by_hand(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "delete it there by hand, then call resolve with outcome not_online"));
    CHECK(test, !club_life_withdraw(club_unclear_post) && club_unclear_names_the_pub());
    CHECK(test, club_unclear_resolve(",\"outcome\":\"not_online\"") && club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.deletes, 0u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void club_unclear_t_online_with_a_typed_number_is_live_and_never_deleted(ctest_t *test) {
    club_unclear_lose(test);
    club_unclear_find_pub(test);
    CHECK(test, club_unclear_resolve(",\"outcome\":\"online\",\"message\":\"42\""));
    CHECK(test, club_unclear_says("this post is online"));
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_life_show(club_unclear_post) && club_unclear_says("state: live"));
    CHECK(test, club_life_withdraw(club_unclear_post) && club_unclear_says("Simple has deleted nothing"));
    club_unclear_deleted_by_hand(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
}

static void club_unclear_ends_live_and_quiet(ctest_t *test) {
    CHECK(test, club_life_show(club_unclear_post) && club_unclear_says("state: live"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void club_unclear_posts_it_anew(ctest_t *test) {
    CHECK(test, club_life_withdraw(club_unclear_post));
    CHECK(test, club_unclear_edit());
    CHECK(test, club_life_approve(club_unclear_post));
    CHECK(test, club_life_schedule(club_unclear_post, CLUB_UNCLEAR_DUE_S));
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
}

static void club_unclear_t_send_again_sends_once_also_after_two_calls_and_a_restart(ctest_t *test) {
    club_unclear_lose(test);
    club_unclear_find_pub(test);
    CHECK(test, club_unclear_resolve(",\"outcome\":\"send_again\""));
    CHECK(test, club_unclear_says("is planned once more"));
    CHECK(test, !club_unclear_resolve(",\"outcome\":\"send_again\""));
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
    CHECK(test, !club_unclear_resolve(",\"outcome\":\"send_again\""));
    club_unclear_ends_live_and_quiet(test);
}

static void club_unclear_takes_no_other_place(ctest_t *test) {
    CHECK(test, !club_unclear_resolve(",\"outcome\":\"online\",\"url\":\"https://t.me/example/42\""));
    CHECK(test, !club_unclear_resolve(",\"outcome\":\"online\",\"url\":\"https://t.me/c/9998887777/42\""));
    CHECK(test, club_unclear_says("not a message in the place this post was sent to"));
}

static void club_unclear_t_a_withdrawn_one_found_online_is_deleted_by_hand(ctest_t *test) {
    club_unclear_lose(test);
    CHECK(test, club_life_withdraw(club_unclear_post));
    club_unclear_find_pub(test);
    CHECK(test, !club_unclear_resolve(",\"outcome\":\"send_again\""));
    club_unclear_takes_no_other_place(test);
    CHECK(test, club_unclear_resolve(",\"outcome\":\"online\",\"url\":\"https://t.me/c/9998887776/42\""));
    CHECK(test, club_unclear_says("Simple does not delete a message whose number was typed by hand"));
    club_unclear_deleted_by_hand(test);
}

static void club_unclear_t_not_online_closes_and_frees_the_post(ctest_t *test) {
    club_unclear_lose(test);
    club_unclear_find_pub(test);
    CHECK(test, club_unclear_resolve(""));
    CHECK(test, club_unclear_says("unclear-test"));
    CHECK(test, club_unclear_resolve(",\"outcome\":\"not_online\""));
    CHECK(test, club_unclear_says("Nothing is sent"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_life_call("posting", "\"action\":\"waiting\"") && !club_unclear_says(club_unclear_pub));
    CHECK(test, club_life_pass(CLUB_UNCLEAR_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    club_unclear_posts_it_anew(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
}

CTEST_SUITE("club_posting_unclear",
            {"a_changed_text_never_makes_a_second_message", club_unclear_t_a_changed_text_never_makes_a_second_message},
            {"a_withdrawal_says_that_the_message_may_be_online",
             club_unclear_t_a_withdrawal_says_that_the_message_may_be_online},
            {"online_with_a_typed_number_is_live_and_never_deleted", club_unclear_t_online_with_a_typed_number_is_live_and_never_deleted},
            {"send_again_sends_once_also_after_two_calls_and_a_restart",
             club_unclear_t_send_again_sends_once_also_after_two_calls_and_a_restart},
            {"a_withdrawn_one_found_online_is_deleted_by_hand", club_unclear_t_a_withdrawn_one_found_online_is_deleted_by_hand},
            {"not_online_closes_and_frees_the_post", club_unclear_t_not_online_closes_and_frees_the_post})
