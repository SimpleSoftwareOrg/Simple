#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

enum {
    CLUB_FIRST_DUE_S = 600,
    CLUB_FIRST_WAIT_S = 900,
    CLUB_FIRST_LONG_AGO_S = 7200
};

typedef struct club_first_refusal {
    club_life_side side;
    const char *word;
    const char *step;
} club_first_refusal;

static const char club_first_wrong_key[] = "the key is wrong or has expired";
static const char club_first_right_key[] = "do=put the right key in place, then switch the channel on again";
static const char club_first_unclear[] = "the key, the channel's number or the right to post was refused";
static const char club_first_check_all[] =
    "do=check the key, the channel's number and the right to post (on Telegram: the bot is an administrator of the channel),"
    " then switch the channel on again";

static void club_first_open(ctest_t *test, char post[CLUB_LIFE_POST_CHARS]) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_compose("first-test", CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_approve(post));
}

static bool club_first_shows(const char *post, const char *words) {
    return club_life_show(post) && strstr(club_life_reply(), words) != NULL;
}

static void club_first_check_stop(ctest_t *test, const club_first_refusal *row, const char *post) {
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_first_shows(post, "state: waiting, the channel is stopped: "));
    CHECK(test, strstr(club_life_reply(), row->word) != NULL);
    CHECK(test, club_life_told("\"action\":\"alerts\"", row->word));
    CHECK(test, strstr(club_life_reply(), row->step) != NULL);
    CHECK(test, club_life_told("\"action\":\"waiting\"", row->word));
    CHECK(test, club_life_told("\"action\":\"status\",\"channel\":10", row->word));
    CHECK(test, strstr(club_life_reply(), row->step) != NULL);
}

static void club_first_refused_then_right(ctest_t *test, const club_first_refusal *row) {
    static char post[CLUB_LIFE_POST_CHARS];
    club_first_open(test, post);
    club_life_telegram.side = row->side;
    CHECK(test, club_life_schedule(post, CLUB_FIRST_DUE_S));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    club_first_check_stop(test, row, post);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
    CHECK(test, club_first_shows(post, "state: live\\u000a"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_sim_stopped());
}

static void club_first_t_a_wrong_token_stops_the_channel_and_says_so(ctest_t *test) {
    static const club_first_refusal rows[2] = {
        {CLUB_LIFE_SIDE_401, club_first_wrong_key, club_first_right_key},
        {CLUB_LIFE_SIDE_NO_SUCH_BOT, club_first_wrong_key, club_first_right_key}};
    club_first_refused_then_right(test, &rows[0]);
    club_first_refused_then_right(test, &rows[1]);
}

static void club_first_t_a_bot_without_the_right_stops_the_channel_and_says_so(ctest_t *test) {
    static const club_first_refusal rows[3] = {
        {CLUB_LIFE_SIDE_403, "no right to post there",
         "do=give the bot or the account the right to post (on Telegram: make the bot an administrator of the channel), then"
         " switch the channel on again"},
        {CLUB_LIFE_SIDE_NO_RIGHTS, club_first_unclear, club_first_check_all},
        {CLUB_LIFE_SIDE_NO_CHAT, club_first_unclear, club_first_check_all}};
    for (uint32_t index = 0; index < 3u; index++) club_first_refused_then_right(test, &rows[index]);
}

static void club_first_t_a_time_long_past_is_refused_and_now_works(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    club_first_open(test, post);
    CHECK(test, !club_life_schedule_at(post, club_life_wall() - CLUB_FIRST_LONG_AGO_S));
    CHECK(test, strstr(club_life_reply(), "Not planned: Friday, 15 January 2027 at 08:00 passed more than 1 h ago, and a post"
                                          " that late is not sent.") != NULL);
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_first_shows(post, "state: approved\\u000a"));
    CHECK(test, club_life_schedule(post, 0u));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_first_shows(post, "state: live\\u000a"));
    CHECK(test, club_sim_stopped());
}

static void club_first_check_deleted_later(ctest_t *test, const char *post) {
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.deletes, 1u);
    CHECK(test, club_first_shows(post, "state: withdrawn\\u000a"));
    CHECK(test, strstr(club_life_reply(), "state=live") == NULL);
}

static void club_first_t_a_withdrawn_post_is_not_called_live(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    club_first_open(test, post);
    CHECK(test, club_life_schedule(post, CLUB_FIRST_DUE_S));
    CHECK(test, club_first_shows(post, "state: scheduled\\u000a"));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK(test, club_life_switch(false));
    CHECK(test, club_life_withdraw(post));
    CHECK(test, club_life_pass(CLUB_FIRST_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.deletes, 0u);
    CHECK(test, club_first_shows(post, "state: withdrawn, the message is still on the channel\\u000a"));
    CHECK(test, strstr(club_life_reply(), "state=live follow=delete_pending") != NULL);
    club_first_check_deleted_later(test, post);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_first",
            {"a_wrong_token_stops_the_channel_and_says_so", club_first_t_a_wrong_token_stops_the_channel_and_says_so},
            {"a_bot_without_the_right_stops_the_channel_and_says_so",
             club_first_t_a_bot_without_the_right_stops_the_channel_and_says_so},
            {"a_time_long_past_is_refused_and_now_works", club_first_t_a_time_long_past_is_refused_and_now_works},
            {"a_withdrawn_post_is_not_called_live", club_first_t_a_withdrawn_post_is_not_called_live})
