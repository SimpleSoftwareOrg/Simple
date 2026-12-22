#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/keys_kit.h"
#include "ctest/ctest.h"

enum { KEYS_AGAIN_WAIT_MS = 720000 };

static const char ask_alerts[] = "\"action\":\"alerts\"";
static const char ask_waiting[] = "\"action\":\"waiting\"";
static const char switch_on[] = "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true";

static bool told(const char *arguments, const char *words) {
    return keys_kit_call("caller01", "posting", arguments) && strstr(keys_kit_reply, words) != NULL;
}

static void check_sent_after_waiting(ctest_t *test, uint32_t first, uint32_t second) {
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, KEYS_AGAIN_WAIT_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, keys_kit_sent.first_used, first);
    CHECK_EQ_U64(test, keys_kit_sent.second_used, second);
    CHECK_EQ_U64(test, keys_kit_sent.posts, first + second);
}

static void check_stopped(ctest_t *test, const char *why) {
    CHECK(test, told(ask_alerts, "kind=channel_halted"));
    CHECK(test, strstr(keys_kit_reply, why) != NULL);
    CHECK(test, strstr(keys_kit_reply, "switch the channel on again") != NULL);
    CHECK(test, told(ask_waiting, "waiting, the channel is stopped"));
}

static void check_goes_once_after_switching_on(ctest_t *test, uint32_t first, uint32_t second) {
    CHECK(test, told(switch_on, "runs again now"));
    check_sent_after_waiting(test, first, second);
    check_sent_after_waiting(test, first, second);
    CHECK(test, told(ask_alerts, "alerts: 0"));
    CHECK(test, clubd_kit_stopped());
}

static void stop_by_removing(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK_EQ_U64(test, keys_kit_change("POST", "/remove", ""), 200);
    CHECK(test, keys_kit_post_due(1));
    check_sent_after_waiting(test, 0, 0);
    check_stopped(test, "not configured");
}

static void stop_by_a_refused_key(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    keys_kit_sent.refused = keys_kit_second;
    CHECK(test, keys_kit_post_due(1));
    check_sent_after_waiting(test, 0, 0);
    CHECK_EQ_U64(test, keys_kit_sent.turned_away, 1);
    check_stopped(test, "the key is wrong or has expired");
}

static void t_a_new_key_and_switching_on_send_the_waiting_post_once(ctest_t *test) {
    stop_by_removing(test);
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    check_sent_after_waiting(test, 0, 0);
    check_goes_once_after_switching_on(test, 0, 1);
}

static void t_a_restart_between_the_new_key_and_switching_on_changes_nothing(ctest_t *test) {
    stop_by_removing(test);
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    CHECK(test, keys_kit_restart());
    check_sent_after_waiting(test, 0, 0);
    check_goes_once_after_switching_on(test, 0, 1);
}

static void t_a_removed_key_leaves_no_previous_one_to_use(ctest_t *test) {
    stop_by_removing(test);
    CHECK(test, keys_kit_change("POST", "/back", "") != 200);
    CHECK(test, told(switch_on, "runs again now"));
    check_sent_after_waiting(test, 0, 0);
    check_stopped(test, "not configured");
    CHECK(test, clubd_kit_stopped());
}

static void t_the_previous_key_and_switching_on_send_the_waiting_post_once(ctest_t *test) {
    stop_by_a_refused_key(test);
    CHECK_EQ_U64(test, keys_kit_change("POST", "/back", ""), 200);
    check_sent_after_waiting(test, 0, 0);
    check_goes_once_after_switching_on(test, 1, 0);
}

CTEST_SUITE("clubd_keys_again",
            {"a_new_key_and_switching_on_send_the_waiting_post_once", t_a_new_key_and_switching_on_send_the_waiting_post_once},
            {"a_restart_between_the_new_key_and_switching_on_changes_nothing",
             t_a_restart_between_the_new_key_and_switching_on_changes_nothing},
            {"a_removed_key_leaves_no_previous_one_to_use", t_a_removed_key_leaves_no_previous_one_to_use},
            {"the_previous_key_and_switching_on_send_the_waiting_post_once",
             t_the_previous_key_and_switching_on_send_the_waiting_post_once})
