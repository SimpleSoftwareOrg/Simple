#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    TROUBLE_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    TROUBLE_CALLS = 14,
    TROUBLE_LEAD_S = 120,
    TROUBLE_LOG_ROOM = 4194304
};

static const char trouble_post_1[] = "a499e880799111b30ed3336c57eb22ac";
static const char trouble_post_2[] = "183291127c4fbc2b8744f2c416b2d563";
static const char *const trouble_secrets[4] = {"fake-access", "fake-refresh-token", "fake-client-secret", "fake-client-id"};
static unsigned char trouble_log[TROUBLE_LOG_ROOM];

static void trouble_open(ctest_t *test) {
    memset(&club_life_google, 0, sizeof club_life_google);
    CHECK(test, club_life_start(TROUBLE_HAS));
    for (uint32_t number = 0; number < TROUBLE_CALLS; number++) {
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

static void trouble_plan(ctest_t *test, const char *post) {
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_schedule(post, TROUBLE_LEAD_S));
    CHECK(test, club_life_pass(2u * TROUBLE_LEAD_S));
}

static bool trouble_holds(const unsigned char *bytes, size_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    for (size_t index = 0; index + needle_len <= length; index++) {
        if (memcmp(bytes + index, needle, needle_len) == 0) return true;
    }
    return false;
}

static void trouble_nothing_told(ctest_t *test) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA);
    size_t length = 0;
    CHECK(test, files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){trouble_log, sizeof trouble_log}, &length) ==
                    PORTS_KFS_OK);
    CHECK(test, trouble_holds(trouble_log, length, "google_test"));
    for (uint32_t secret = 0; secret < 4u; secret++) {
        CHECK(test, !trouble_holds(trouble_log, length, trouble_secrets[secret]));
        CHECK(test, strstr(club_life_reply(), trouble_secrets[secret]) == NULL);
        for (uint32_t line = 0; line < club_sim_host.line_count && line < HOSTSIM_LINES; line++) {
            CHECK(test, strstr(club_sim_host.lines[line].text, trouble_secrets[secret]) == NULL);
        }
    }
}

static void trouble_refused(ctest_t *test, uint16_t status, const char *words) {
    trouble_open(test);
    club_life_google.token_status = status;
    trouble_plan(test, trouble_post_1);
    CHECK_EQ_U64(test, club_life_google.tokens, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 0);
    CHECK(test, club_life_told("\"action\":\"alerts\"", words));
    trouble_nothing_told(test);
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 4));
    CHECK_EQ_U64(test, club_life_google.tokens, 1);
    club_life_google.token_status = 0;
    CHECK(test, club_life_call("posting", "\"action\":\"switch_set\",\"channel\":3,\"enabled\":true,\"old_publisher_stopped\":true"));
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 4));
    CHECK_EQ_U64(test, club_life_google.tokens, 2);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_trouble_a_refused_key_is_named_and_put_right(ctest_t *test) {
    trouble_refused(test, 400, "the refresh token was refused");
    trouble_refused(test, 401, "the client id or the client secret was refused");
}

static void club_life_google_trouble_a_failing_side_delays_the_post(ctest_t *test) {
    trouble_open(test);
    club_life_google.token_status = 503;
    trouble_plan(test, trouble_post_1);
    CHECK_EQ_U64(test, club_life_google.posts, 0);
    CHECK(test, club_life_google.tokens >= 1u && club_life_google.tokens <= 3u);
    club_life_google.token_status = 0;
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 4));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    trouble_nothing_told(test);
}

static void club_life_google_trouble_a_token_that_has_run_out_is_replaced(ctest_t *test) {
    trouble_open(test);
    trouble_plan(test, trouble_post_1);
    CHECK_EQ_U64(test, club_life_google.tokens, 1);
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    trouble_plan(test, trouble_post_2);
    CHECK_EQ_U64(test, club_life_google.tokens, 2);
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    trouble_nothing_told(test);
}

static void club_life_google_trouble_a_lost_answer_does_not_double_the_post(ctest_t *test) {
    trouble_open(test);
    club_life_google.lose_posts = CLUB_LIFE_GOOGLE_ALL;
    trouble_plan(test, trouble_post_1);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, club_life_restart(TROUBLE_HAS));
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 2));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, club_life_google.others >= 1u);
}

CTEST_SUITE("club_life_google_trouble",
            {"a_refused_key_is_named_and_put_right", club_life_google_trouble_a_refused_key_is_named_and_put_right},
            {"a_failing_side_delays_the_post", club_life_google_trouble_a_failing_side_delays_the_post},
            {"a_token_that_has_run_out_is_replaced", club_life_google_trouble_a_token_that_has_run_out_is_replaced},
            {"a_lost_answer_does_not_double_the_post", club_life_google_trouble_a_lost_answer_does_not_double_the_post})
