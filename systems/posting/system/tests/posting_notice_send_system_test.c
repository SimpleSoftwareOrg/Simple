#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_notices_kit.h"

enum { SEND_SYS_WAIT_S = 60, SEND_SYS_DAY_TICKS = 1440, SEND_SYS_NO_SECRET = 6, SEND_SYS_NOT_REACHED = OUTCALL_OUTCOME_UNREACHABLE };

static const char SEND_SYS_ON[] = "{\"kind\":\"notices\",\"chat\":\"-1001234567890\",\"enabled\":true}";
static const char SEND_SYS_SHOW[] = "{\"kind\":\"notices\"}";
static const char SEND_SYS_ARRIVED[] =
    "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\"},\"text\":\"x\"}}";

static const char SEND_SYS_FIRST[] = "Simple will write here from now on. If this is not your staff group, switch it off.";
static const char SEND_SYS_PUBLIC[] =
    "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\",\"username\":\"winter_ball\"}}}";
static const char SEND_SYS_MOVED[] =
    "{\"ok\":false,\"error_code\":400,\"parameters\":{\"migrate_to_chat_id\":-1009876543210}}";

static uint32_t send_sys_requests(ctest_t *test, uint32_t ticks) {
    uint32_t before = e2e_area_count_kind(approval_kit_bench(), CHANNELS_OUTCALL_REQUEST);
    for (uint32_t tick = 0; tick < ticks; tick++) {
        CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), SEND_SYS_WAIT_S - 2), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 1u), EVSTEP_DONE);
    }
    return e2e_area_count_kind(approval_kit_bench(), CHANNELS_OUTCALL_REQUEST) - before;
}

static void send_sys_on(ctest_t *test) {
    notices_kit_open(test);
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), 1u, EDITORIAL_ROUTE_ID_CHAT, "-1001111111111"), EVSTEP_DONE);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, SEND_SYS_ON));
    CHECK(test, approval_kit_says("Messages about alerts are on."));
}

static void send_sys_until(ctest_t *test) {
    uint32_t ticks = 0u;
    while (ticks < SEND_SYS_DAY_TICKS && send_sys_requests(test, 1u) == 0u) ticks += 1u;
    CHECK(test, ticks < SEND_SYS_DAY_TICKS);
}

static void send_sys_answer(ctest_t *test, uint16_t status, uint8_t outcome, const char *body) {
    const e2e_answer_spec answer = {.status = status, .outcome = outcome, .exchanged = status != 0u ? 1u : 0u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void send_sys_first(ctest_t *test) {
    send_sys_on(test);
    send_sys_until(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), SEND_SYS_FIRST));
}

static void send_sys_run(ctest_t *test) {
    send_sys_first(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Open in all"));
    send_sys_answer(test, 200u, 0u, SEND_SYS_ARRIVED);
    send_sys_until(test);
}

static void send_sys_shows(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, SEND_SYS_SHOW));
    CHECK_EQ_STR(test, approval_kit_says(words) ? words : approval_kit_reply(), words);
}

static void t_notice_sys_one_message_reaches_the_staff_chat(ctest_t *test) {
    posting_bench *bench = approval_kit_bench();
    send_sys_run(test);
    CHECK(test, e2e_area_has_request_text(bench, "{\"chat_id\":-1001234567890,\"text\":\""));
    CHECK(test, e2e_area_has_request_text(bench, "\"link_preview_options\":{\"is_disabled\":true}"));
    CHECK(test, e2e_area_has_request_text(bench, "TELEGRAM_STAFF_BOT_TOKEN"));
    CHECK(test, e2e_area_has_request_text(bench, "Open in all: 1."));
    CHECK(test, !e2e_area_has_request_text(bench, "-1001111111111"));
    send_sys_answer(test, 200u, 0u, SEND_SYS_ARRIVED);
    send_sys_shows(test, "It arrived.");
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 0u);
}

static void t_notice_sys_nothing_leaves_while_off(ctest_t *test) {
    notices_kit_open(test);
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), 1u, EDITORIAL_ROUTE_ID_CHAT, "-1001111111111"), EVSTEP_DONE);
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 0u);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\"}"));
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 0u);
}

static void t_notice_sys_a_channel_is_never_the_staff_chat(ctest_t *test) {
    static const char same[] = "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1001234567890\"}]}";
    notices_kit_open(test);
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), 1u, EDITORIAL_ROUTE_ID_CHAT, "-1001234567890"), EVSTEP_DONE);
    CHECK(test, !approval_kit_tool(test, NOTICES_TOOL_RULE, SEND_SYS_ON));
    CHECK(test, approval_kit_says("posts go out in this chat"));
    send_sys_on(test);
    CHECK(test, !approval_kit_tool(test, POSTING_SETUP_TOOL_ROUTE_IDS, same));
    CHECK(test, approval_kit_says("this is the staff chat"));
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), 1u, EDITORIAL_ROUTE_ID_CHAT, "-1001234567890"), EVSTEP_DONE);
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 0u);
}

static void t_notice_sys_a_lost_answer_is_not_sent_again(ctest_t *test) {
    send_sys_run(test);
    approval_kit_restart(test);
    CHECK_EQ_U64(test, send_sys_requests(test, 5u), 0u);
    send_sys_shows(test, "It may not have arrived: no answer came.");
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 1u);
    CHECK_EQ_U64(test, send_sys_requests(test, 60u), 0u);
}

static void t_notice_sys_no_answer_at_all_is_not_sent_again(ctest_t *test) {
    send_sys_run(test);
    CHECK_EQ_U64(test, send_sys_requests(test, 60u), 0u);
    send_sys_shows(test, "It may not have arrived: no answer came.");
}

static void t_notice_sys_a_service_not_reached_is_said_and_tried_later(ctest_t *test) {
    send_sys_run(test);
    send_sys_answer(test, 0u, SEND_SYS_NOT_REACHED, NULL);
    send_sys_shows(test, "the service could not be reached");
    CHECK_EQ_U64(test, send_sys_requests(test, 58u), 0u);
    CHECK_EQ_U64(test, send_sys_requests(test, 5u), 1u);
    send_sys_answer(test, 200u, 0u, SEND_SYS_ARRIVED);
    send_sys_shows(test, "It arrived.");
}

static void t_notice_sys_a_switch_off_stops_the_message_on_its_way(ctest_t *test) {
    uint32_t wanted = 0u;
    send_sys_on(test);
    for (uint32_t tick = 0; tick < SEND_SYS_DAY_TICKS && wanted == 0u; tick++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, SEND_SYS_WAIT_S), EVSTEP_DONE);
        wanted = posting_bench_count_kind(approval_kit_bench(), EDITORIAL_NOTICE_WANTED);
        CHECK_EQ_U64(test, posting_bench_count_kind(approval_kit_bench(), CHANNELS_OUTCALL_REQUEST), 0u);
    }
    CHECK_EQ_U64(test, wanted, 1u);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\",\"enabled\":false}"));
    CHECK_EQ_U64(test, send_sys_requests(test, 60u), 0u);
    send_sys_shows(test, "the messages were switched off");
}

static void send_sys_off(ctest_t *test, const char *why) {
    static const char again[] = "{\"kind\":\"notices\",\"enabled\":true}";
    CHECK_EQ_U64(test, send_sys_requests(test, SEND_SYS_DAY_TICKS), 0u);
    send_sys_shows(test, "Messages about alerts are off");
    send_sys_shows(test, why);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alert kind=staff_bot ") && approval_kit_says("the staff bot is switched off"));
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, again));
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("staff_bot"));
    send_sys_until(test);
}

static void send_sys_stopped(ctest_t *test, const char *why) {
    send_sys_off(test, why);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Open in all"));
}

static void t_notice_sys_a_public_chat_never_hears_an_alert(ctest_t *test) {
    send_sys_first(test);
    send_sys_answer(test, 200u, 0u, SEND_SYS_PUBLIC);
    send_sys_stopped(test, "no private group");
}

static void t_notice_sys_a_missing_key_switches_off_and_says_why(ctest_t *test) {
    send_sys_run(test);
    send_sys_answer(test, 0u, SEND_SYS_NO_SECRET, NULL);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("or it is the key of the bot that posts; the staff group needs a bot of its own"));
    send_sys_off(test, "the key of the bot for the staff chat is missing");
    send_sys_answer(test, 200u, 0u, SEND_SYS_ARRIVED);
    send_sys_shows(test, "It arrived.");
}

static void t_notice_sys_a_moved_group_is_told_not_followed(ctest_t *test) {
    send_sys_first(test);
    send_sys_answer(test, 400u, 0u, SEND_SYS_MOVED);
    send_sys_stopped(test, "names the new number -1009876543210.");
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "\"chat_id\":-1009876543210"));
}

static void t_notice_sys_a_lost_first_answer_starts_nothing(ctest_t *test) {
    send_sys_first(test);
    approval_kit_restart(test);
    send_sys_stopped(test, "no answer came");
}

static void t_notice_sys_another_chat_hears_everything_again(ctest_t *test) {
    static const char other[] = "{\"kind\":\"notices\",\"chat\":\"-1009876543210\"}";
    static const char arrived[] = "{\"ok\":true,\"result\":{\"message_id\":8,\"chat\":{\"id\":-1009876543210,\"type\":\"group\"}}}";
    send_sys_run(test);
    send_sys_answer(test, 200u, 0u, SEND_SYS_ARRIVED);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, other));
    send_sys_until(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "{\"chat_id\":-1009876543210,\"text\":\"Simple will write here"));
    send_sys_answer(test, 200u, 0u, arrived);
    send_sys_until(test);
    send_sys_answer(test, 200u, 0u, arrived);
    send_sys_shows(test, "alerts: 1.\nIt arrived.");
}

CTEST_SUITE("posting_notice_send_system",
            {"a_public_chat_never_hears_an_alert", t_notice_sys_a_public_chat_never_hears_an_alert},
            {"a_moved_group_is_told_not_followed", t_notice_sys_a_moved_group_is_told_not_followed},
            {"a_lost_first_answer_starts_nothing", t_notice_sys_a_lost_first_answer_starts_nothing},
            {"another_chat_hears_everything_again", t_notice_sys_another_chat_hears_everything_again},
            {"one_message_reaches_the_staff_chat", t_notice_sys_one_message_reaches_the_staff_chat},
            {"nothing_leaves_while_off", t_notice_sys_nothing_leaves_while_off},
            {"a_channel_is_never_the_staff_chat", t_notice_sys_a_channel_is_never_the_staff_chat},
            {"a_lost_answer_is_not_sent_again", t_notice_sys_a_lost_answer_is_not_sent_again},
            {"no_answer_at_all_is_not_sent_again", t_notice_sys_no_answer_at_all_is_not_sent_again},
            {"a_service_not_reached_is_said_and_tried_later", t_notice_sys_a_service_not_reached_is_said_and_tried_later},
            {"a_missing_key_switches_off_and_says_why", t_notice_sys_a_missing_key_switches_off_and_says_why},
            {"a_switch_off_stops_the_message_on_its_way", t_notice_sys_a_switch_off_stops_the_message_on_its_way})
