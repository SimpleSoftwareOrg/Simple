#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

enum { ASKS_CODE = 16, ASKS_TOOL_CHANNEL_SET = 10, ASKS_TOOL_ROUTE_IDS = 13 };

static const char asks_plain[] = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}";
static char asks_post[TWO_WEEKS_HEX_MAX];
static char asks_code[ASKS_CODE + 1];
static char asks_args[256];

static bool asks_is_on(void) {
    return posting_bench_sync(two_weeks_state()->bench)->channels[TWO_WEEKS_CHANNEL - 1].switch_on != 0u;
}

static bool asks_says(const char *words) {
    return strstr(two_weeks_state()->reply, words) != NULL;
}

static bool asks_call_as(ctest_t *test, uint32_t person, const char *code) {
    int length = snprintf(asks_args, sizeof asks_args, "%s", asks_plain);
    if (code[0] != '\0') {
        length = snprintf(asks_args, sizeof asks_args, "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"leaves\":\"%s\"}", code);
    }
    CHECK(test, length > 0 && (size_t)length < sizeof asks_args);
    return two_weeks_switch_as(test, person, asks_args);
}

static bool asks_call(ctest_t *test, const char *code) {
    return asks_call_as(test, TWO_WEEKS_OWNER, code);
}

static void asks_is_shown_the_list(ctest_t *test, const char *code) {
    const char *found;
    CHECK(test, !asks_call(test, code));
    found = strstr(two_weeks_state()->reply, "leaves=\"");
    CHECK(test, found != NULL && asks_says(asks_post) && !asks_is_on());
    asks_code[0] = '\0';
    if (found != NULL) (void)snprintf(asks_code, sizeof asks_code, "%.16s", found + strlen("leaves=\""));
}

static void asks_post_waits(ctest_t *test) {
    const two_weeks_draft_spec draft = {.key = "week-asks", .start_utc = two_weeks_local_utc(0, 0, 0),
                                        .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    two_weeks_open_sunday(test, true);
    CHECK(test, asks_is_on() && !asks_says("leaves="));
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(asks_post, two_weeks_state()->last_post, sizeof asks_post);
    CHECK(test, two_weeks_approve(test, asks_post, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, asks_post, two_weeks_local_utc(1, 18, 0)));
}

static bool asks_set_enabled(ctest_t *test, bool enabled) {
    return two_weeks_call(test, EDITORIAL_SCOPE, ASKS_TOOL_CHANNEL_SET,
                          enabled ? "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"weekly_bot\"}"
                                  : "{\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"weekly_bot\"}");
}

static void t_a_waiting_post_is_shown_before_it_can_go_out(ctest_t *test) {
    asks_post_waits(test);
    CHECK(test, two_weeks_switch(test, false) && !asks_is_on());
    asks_is_shown_the_list(test, "");
    asks_is_shown_the_list(test, "0123456789abcdef");
    CHECK(test, asks_says("the code is not the one of this list"));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
}

static void t_the_code_sends_it_also_after_a_restart(ctest_t *test) {
    asks_post_waits(test);
    CHECK(test, two_weeks_switch(test, false));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    asks_is_shown_the_list(test, "");
    two_weeks_restart(test);
    CHECK(test, !asks_is_on());
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    CHECK(test, asks_call(test, asks_code) && asks_is_on());
    two_weeks_drain_now(test);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 1u);
    CHECK(test, asks_call(test, "") && asks_says("Channel 1 is on already"));
}

static bool asks_other_sees(ctest_t *test, const char *code, const char *seen) {
    return !asks_call_as(test, TWO_WEEKS_APPROVER, code) && asks_says(seen) && !asks_is_on();
}

static void t_one_owner_sees_the_code_of_the_other(ctest_t *test) {
    char first[ASKS_CODE + 1];
    asks_post_waits(test);
    two_weeks_make_the_approver_an_owner(test);
    CHECK(test, two_weeks_switch(test, false));
    asks_is_shown_the_list(test, "");
    memcpy(first, asks_code, sizeof first);
    CHECK(test, asks_other_sees(test, "", first));
    CHECK(test, two_weeks_schedule_utc(test, asks_post, two_weeks_local_utc(1, 19, 0)));
    CHECK(test, asks_other_sees(test, first, "leaves=") && !asks_says(first));
}

static void t_the_other_owner_switches_on_with_the_code(ctest_t *test) {
    asks_post_waits(test);
    two_weeks_make_the_approver_an_owner(test);
    CHECK(test, two_weeks_switch(test, false));
    asks_is_shown_the_list(test, "");
    CHECK(test, asks_call_as(test, TWO_WEEKS_APPROVER, asks_code) && asks_is_on());
    CHECK(test, asks_call(test, asks_code) && asks_says("Channel 1 is on already"));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 1));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 1u);
}

static void t_a_post_that_is_gone_asks_for_nothing(ctest_t *test) {
    asks_post_waits(test);
    CHECK(test, two_weeks_switch(test, false));
    CHECK(test, two_weeks_withdraw(test, asks_post));
    CHECK(test, asks_call(test, "") && asks_is_on() && asks_says("Updated publish switch."));
}

static void t_enabling_a_channel_sends_nothing(ctest_t *test) {
    asks_post_waits(test);
    CHECK(test, asks_set_enabled(test, false) && !asks_is_on());
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK(test, asks_set_enabled(test, true) && !asks_is_on());
    two_weeks_drain_now(test);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    asks_is_shown_the_list(test, "");
    CHECK(test, asks_call(test, asks_code) && asks_is_on());
}

static void asks_nothing_leaves_after_the_place_moved(ctest_t *test) {
    CHECK(test, asks_is_on());
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    CHECK(test, two_weeks_call(test, EDITORIAL_SCOPE, POSTING_TOOL_WAITING, "{}") && asks_says(asks_post) && asks_says("action=approve"));
}

static void t_a_channel_that_gets_another_place_sends_nothing(ctest_t *test) {
    asks_post_waits(test);
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_REAL_CHAT));
    asks_nothing_leaves_after_the_place_moved(test);
}

static void t_a_descriptor_that_disables_is_heard_by_all(ctest_t *test) {
    const e2e_chan_spec desc = {.channel = TWO_WEEKS_CHANNEL, .mode = EDITORIAL_MODE_API, .service = 1u, .flags = 3u, .image_max = 1u,
                                .outcome_class = 2u, .is_off = 1u};
    asks_post_waits(test);
    CHECK_EQ_I64(test, e2e_set_channel(two_weeks_state()->bench, &desc), EVSTEP_DONE);
    CHECK(test, !asks_is_on() && !asks_call(test, "") && asks_says("channel must be enabled"));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK(test, asks_set_enabled(test, true) && asks_says("Publishing is switched off on this channel now."));
    two_weeks_drain_now(test);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
}

static void asks_post_waits_for_a_place(ctest_t *test) {
    const two_weeks_draft_spec draft = {.key = "week-asks", .start_utc = two_weeks_local_utc(0, 0, 0),
                                        .text = TWO_WEEKS_WEEK_ONE_TEXT, .pic = TWO_WEEKS_PIC_ONE};
    two_weeks_open_sunday(test, true);
    CHECK(test, two_weeks_call(test, EDITORIAL_SCOPE, ASKS_TOOL_ROUTE_IDS, "{\"route_id\":0,\"channel\":1,\"destinations\":[]}"));
    two_weeks_advance_to(test, two_weeks_local_utc(0, 11, 0));
    CHECK(test, two_weeks_compose(test, &draft));
    memcpy(asks_post, two_weeks_state()->last_post, sizeof asks_post);
    CHECK(test, two_weeks_approve(test, asks_post, TWO_WEEKS_TEST_CHAT, TWO_WEEKS_TEST_KEY));
    CHECK(test, two_weeks_schedule_utc(test, asks_post, two_weeks_local_utc(1, 18, 0)));
}

static void asks_sent_once(ctest_t *test, uint32_t before) {
    two_weeks_drain_now(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 23, 0));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, before + 1u);
}

static void t_the_first_place_names_the_post_and_sends_it_once(ctest_t *test) {
    asks_post_waits_for_a_place(test);
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT));
    CHECK(test, asks_says("These posts waited for a destination and go out there by themselves:\n") && asks_says(asks_post));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT) && !asks_says(asks_post));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    asks_sent_once(test, 0u);
}

static void t_a_place_set_after_the_time_sends_at_once_and_says_so(ctest_t *test) {
    asks_post_waits_for_a_place(test);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT) && asks_says(": at once, its time has come") && asks_says(asks_post));
    asks_sent_once(test, 0u);
}

static void t_a_place_set_after_the_limit_names_no_post_and_sends_none(ctest_t *test) {
    asks_post_waits_for_a_place(test);
    two_weeks_advance_to(test, two_weeks_local_utc(2, 1, 0));
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT) && !asks_says(asks_post));
    two_weeks_drain_now(test);
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
}

static void t_the_first_place_of_a_channel_that_is_off_names_switch_set(ctest_t *test) {
    asks_post_waits_for_a_place(test);
    CHECK(test, two_weeks_switch(test, false) && two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT));
    CHECK(test, asks_says("they go out there once the channel is switched on with switch_set:\n") && asks_says(asks_post));
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
}

static void t_the_first_place_after_another_account_sends_nothing(ctest_t *test) {
    const editorial_channel_account live = {.channel = 1u, .account = EDITORIAL_ACCOUNT_LIVE};
    const editorial_channel_account again = {.channel = 1u, .account = EDITORIAL_ACCOUNT_TEST};
    asks_post_waits_for_a_place(test);
    CHECK_EQ_I64(test, posting_bench_step(two_weeks_state()->bench, EDITORIAL_CHANNEL_ACCOUNT, &live, sizeof live), EVSTEP_DONE);
    CHECK(test, two_weeks_set_dest(test, TWO_WEEKS_TEST_CHAT) && !asks_says(asks_post));
    CHECK_EQ_I64(test, posting_bench_step(two_weeks_state()->bench, EDITORIAL_CHANNEL_ACCOUNT, &again, sizeof again), EVSTEP_DONE);
    two_weeks_advance_to(test, two_weeks_local_utc(1, 18, 30));
    CHECK_EQ_U64(test, two_weeks_state()->call_count, 0u);
}

CTEST_SUITE("posting_switch_asks",
            {"a_channel_that_gets_another_place_sends_nothing", t_a_channel_that_gets_another_place_sends_nothing},
            {"a_descriptor_that_disables_is_heard_by_all", t_a_descriptor_that_disables_is_heard_by_all},
            {"a_place_set_after_the_limit_names_no_post_and_sends_none", t_a_place_set_after_the_limit_names_no_post_and_sends_none},
            {"a_place_set_after_the_time_sends_at_once_and_says_so", t_a_place_set_after_the_time_sends_at_once_and_says_so},
            {"the_first_place_after_another_account_sends_nothing", t_the_first_place_after_another_account_sends_nothing},
            {"the_first_place_names_the_post_and_sends_it_once", t_the_first_place_names_the_post_and_sends_it_once},
            {"the_first_place_of_a_channel_that_is_off_names_switch_set", t_the_first_place_of_a_channel_that_is_off_names_switch_set},
            {"a_waiting_post_is_shown_before_it_can_go_out", t_a_waiting_post_is_shown_before_it_can_go_out},
            {"the_code_sends_it_also_after_a_restart", t_the_code_sends_it_also_after_a_restart},
            {"one_owner_sees_the_code_of_the_other", t_one_owner_sees_the_code_of_the_other},
            {"the_other_owner_switches_on_with_the_code", t_the_other_owner_switches_on_with_the_code},
            {"a_post_that_is_gone_asks_for_nothing", t_a_post_that_is_gone_asks_for_nothing},
            {"enabling_a_channel_sends_nothing", t_enabling_a_channel_sends_nothing})
