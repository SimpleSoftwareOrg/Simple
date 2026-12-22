#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum { TOKEN_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE, TOKEN_CALLS = 14, TOKEN_LEAD_S = 120 };

static const char token_post_1[] = "a499e880799111b30ed3336c57eb22ac";
static const char token_post_2[] = "183291127c4fbc2b8744f2c416b2d563";

static void token_open(ctest_t *test) {
    CHECK(test, club_life_start(TOKEN_HAS));
    for (uint32_t number = 0; number < TOKEN_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup());
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3"));
    for (uint32_t number = 1; number <= 2u; number++) {
        club_order_world_picture(number, "night.jpg");
        club_order_world_set(number, 0, "published");
    }
    CHECK(test, club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60));
}

static void token_plan(ctest_t *test, const char *post) {
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_schedule(post, TOKEN_LEAD_S));
    CHECK(test, club_life_pass(2u * TOKEN_LEAD_S));
}

static void club_life_google_token_the_first_post_gets_a_token_and_leaves(ctest_t *test) {
    token_open(test);
    token_plan(test, token_post_1);
    CHECK_EQ_U64(test, club_life_google.tokens, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_token_switching_on_again_helps(ctest_t *test) {
    token_open(test);
    token_plan(test, token_post_1);
    CHECK(test, club_life_call("posting", "\"action\":\"switch_set\",\"channel\":3,\"enabled\":true,\"old_publisher_stopped\":true"));
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 2));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_token_a_restart_does_not_stop_the_channel(ctest_t *test) {
    token_open(test);
    token_plan(test, token_post_1);
    CHECK(test, club_life_restart(TOKEN_HAS));
    token_plan(test, token_post_2);
    CHECK_EQ_U64(test, club_life_google.posts, 2);
}

CTEST_SUITE("club_life_google_token",
            {"the_first_post_gets_a_token_and_leaves", club_life_google_token_the_first_post_gets_a_token_and_leaves},
            {"switching_on_again_helps", club_life_google_token_switching_on_again_helps},
            {"a_restart_does_not_stop_the_channel", club_life_google_token_a_restart_does_not_stop_the_channel})
