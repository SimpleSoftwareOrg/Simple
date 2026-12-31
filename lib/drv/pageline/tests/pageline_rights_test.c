#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

enum { TOKEN_EXP_UTC = 2000000000 };

static void t_rights_lost_at_greeting_sends_over_not_hello(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_open("page01");
    pageline_kit_state.default_standing = PAGELINE_LEFT;
    CHECK(test, pageline_kit_feed_text(client, "{\"v\":1,\"hello\":{\"mark\":\"1\"}}"));
    pageline_kit_turns(2);
    CHECK(test, pageline_kit_output_contains(client, "{\"n\":1,\"over\":\"sign-in\"}"));
    CHECK(test, !pageline_kit_output_contains(client, "\"hello\""));
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1008u);
    CHECK(test, client->closed);
    CHECK(test, pageline_kit_slots_clean());
}

static void t_rights_rechecked_every_5s_and_nothing_after_over(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    pageline_kit_state.per_person_standing[1] = PAGELINE_PAUSED + 1u;
    pageline_kit_wait(PAGELINE_RIGHTS_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_output_contains(client, "{\"n\":2,\"over\":\"sign-in\"}"));
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1008u);
    CHECK(test, client->closed);
    CHECK(test, pageline_kit_slots_clean());
}

static void t_access_lost_before_naming_page_sends_over(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/secret\",\"mark\":\"1\"}]}}");
    pageline_kit_set_page("/secret", 2u, false);
    pageline_kit_state.mark = 2u;
    pageline_kit_state.per_person_standing[1] = PAGELINE_LEFT + 1u;
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_turns(3);
    CHECK(test, pageline_kit_output_contains(client, "{\"n\":2,\"over\":\"sign-in\"}"));
    CHECK(test, !pageline_kit_output_contains(client, "/secret"));
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1008u);
    CHECK(test, client->closed);
}

static void t_sign_in_end_closes_immediately(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    pageline_kit_wall_set(TOKEN_EXP_UTC + EDGETOKEN_SKEW_S - 1);
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, !client->closed);
    pageline_kit_wall_set(TOKEN_EXP_UTC + EDGETOKEN_SKEW_S);
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_output_contains(client, "{\"n\":2,\"over\":\"sign-in\"}"));
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1008u);
    CHECK(test, client->closed);
}

static void t_restart_closes_lines_with_1001(ctest_t *test) {
    pageline_kit_client *first;
    pageline_kit_client *second;
    CHECK(test, pageline_kit_start());
    first = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, pageline_kit_restart());
    pageline_kit_turns(1);
    CHECK(test, first->closed);
    CHECK_EQ_U64(test, pageline_kit_last_close(first), 1001u);
    CHECK(test, pageline_kit_slots_clean());
    second = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, second != NULL && !second->closed);
}

static void t_stop_closes_with_1001_and_caps_at_2s(ctest_t *test) {
    pageline_kit_client *good;
    pageline_kit_client *stalled;
    CHECK(test, pageline_kit_start());
    good = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    stalled = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    stalled->window = stalled->out_len;
    pageline_stop(&pageline_kit_driver);
    pageline_kit_turns(1);
    CHECK(test, good->closed && !stalled->closed);
    CHECK_EQ_U64(test, pageline_kit_last_close(good), 1001u);
    CHECK(test, !pageline_stopped(&pageline_kit_driver));
    pageline_kit_wait(PAGELINE_STOP_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !stalled->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, stalled->closed && pageline_stopped(&pageline_kit_driver));
    CHECK(test, pageline_kit_slots_clean());
}

CTEST_SUITE("pageline_rights",
            {"rights_lost_at_greeting_sends_over_not_hello", t_rights_lost_at_greeting_sends_over_not_hello},
            {"rights_rechecked_every_5s_and_nothing_after_over", t_rights_rechecked_every_5s_and_nothing_after_over},
            {"access_lost_before_naming_page_sends_over", t_access_lost_before_naming_page_sends_over},
            {"sign_in_end_closes_immediately", t_sign_in_end_closes_immediately},
            {"restart_closes_lines_with_1001", t_restart_closes_lines_with_1001},
            {"stop_closes_with_1001_and_caps_at_2s", t_stop_closes_with_1001_and_caps_at_2s})
