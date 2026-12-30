#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum { STATE_SOON_S = 120, STATE_PAUSE_SOON_S = 1200, STATE_PAUSED_MS = 240000, STATE_MINUTE_MS = 60000, STATE_WHILE = 21, STATE_OK = 200 };

static const char state_too_many[] = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 90000\","
                                     "\"parameters\":{\"retry_after\":90000}}";
static const char state_off[] = "\"action\":\"switch_set\",\"channel\":1,\"enabled\":false";

static bool state_paused(void) {
    bool ran;
    if (!posts_kit_open(0u) || !posts_kit_plan(POSTS_KIT_WAITING, STATE_PAUSE_SOON_S)) return false;
    keys_kit_sent.wrong = state_too_many;
    ran = posts_kit_plan(POSTS_KIT_EMOJI, STATE_SOON_S) && posts_kit_run(1u, STATE_PAUSED_MS);
    keys_kit_sent.wrong = NULL;
    return ran;
}

static void state_check_place(ctest_t *test, const char *state) {
    CHECK(test, posts_kit_run(STATE_WHILE, STATE_MINUTE_MS) && posts_kit_look_at(POSTS_KIT_EMOJI, "page01"));
    CHECK(test, posts_kit_fact("state", state));
    CHECK(test, !posts_kit_fact("state", "stopped"));
}

static void t_a_switched_off_channel_is_not_called_stopped(ctest_t *test) {
    CHECK(test, state_paused() && posts_kit_call(state_off));
    state_check_place(test, "switched_off");
}

static void t_a_channel_without_a_key_is_not_called_stopped(ctest_t *test) {
    CHECK(test, state_paused() && keys_kit_change("POST", "/remove", "") == STATE_OK);
    state_check_place(test, "no_key");
}

CTEST_SUITE("clubd_page_posts_state", {"a_switched_off_channel_is_not_called_stopped", t_a_switched_off_channel_is_not_called_stopped},
            {"a_channel_without_a_key_is_not_called_stopped", t_a_channel_without_a_key_is_not_called_stopped})
