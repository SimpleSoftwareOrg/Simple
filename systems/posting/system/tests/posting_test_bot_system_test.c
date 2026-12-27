#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { TBOT_CHANNEL = 1, TBOT_RULE_TOOL = 18, TBOT_SOON = POSTING_BENCH_START_UTC + 50, TBOT_ROOM = 128, TBOT_ARGS = 320, TBOT_LATER_S = 3600,
       TBOT_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char TBOT_OWNER[] = "owner@venue-example.test";
static const char TBOT_ON[] = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}";
static const char TBOT_OFF[] = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":false}";
static const char TBOT_PAIR[] = "{\"post_id\":\"10000000000000000000000000000029\",\"content_hash\":\"%.64s\"}";
static const char TBOT_PERIOD[] =
    "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":\"10000000000000000000000000000029\",\"content_hash\":\"%.64s\"}]}";
static const char TBOT_OLD_SHEET[] = "the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show";
static const char TBOT_ANSWER[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"username\":\"example_one\",\"type\":\"channel\"}}}";
static const char TBOT_PICTURE[] = "https://media.example.test/poster.jpg";
static const char TBOT_DELETED[] = "{\"ok\":true,\"result\":true}";
static const char TBOT_ALERT[] = " reason=still online, to be deleted there by hand: this channel has another destination since it went out ";

static uint32_t tbot_calls_naming(const char *key) {
    const evstep_area *area = &approval_kit_bench()->area;
    core_str_t name = core_str_from_cstr(key);
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        core_str_t whole = {.ptr = (const char *)rec.payload, .len = rec.head.len};
        if (rec.head.kind == CHANNELS_OUTCALL_REQUEST && core_str_find(whole, name) != CORE_NPOS) found += 1u;
        offset += rec.size;
    }
    return found;
}

static void tbot_calls_are(ctest_t *test, uint32_t of_test, uint32_t of_live) {
    CHECK_EQ_U64(test, tbot_calls_naming("TELEGRAM_BOT_TOKEN_TEST"), of_test);
    CHECK_EQ_U64(test, tbot_calls_naming("TELEGRAM_BOT_TOKEN"), of_test + of_live);
    CHECK_EQ_U64(test, approval_kit_calls(), of_test + of_live);
}

static void tbot_owner(ctest_t *test) {
    static unsigned char room[TBOT_ROOM];
    people_added person = {.person = APPROVAL_KIT_PERSON, .email_bytes = sizeof TBOT_OWNER - 1u};
    people_owners_seeded seed = {.count = 1u, .email_1_bytes = sizeof TBOT_OWNER - 1u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, TBOT_OWNER, sizeof TBOT_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                            (uint32_t)(sizeof person + sizeof TBOT_OWNER - 1u)), EVSTEP_DONE);
    memcpy(room, &seed, sizeof seed);
    memcpy(room + sizeof seed, TBOT_OWNER, sizeof TBOT_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                            (uint32_t)(sizeof seed + sizeof TBOT_OWNER - 1u)), EVSTEP_DONE);
}

static void tbot_open(ctest_t *test, uint8_t account) {
    approval_kit_open(test, TBOT_CHANNEL, TBOT_CAN_BOTH);
    tbot_owner(test);
    if (account == EDITORIAL_ACCOUNT_TEST) CHECK(test, approval_kit_tool(test, TBOT_RULE_TOOL, TBOT_ON));
}

static void tbot_mark_in_the_log(ctest_t *test, uint8_t account) {
    const editorial_channel_account item = {.channel = TBOT_CHANNEL, .account = account};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_ACCOUNT, &item, sizeof item), EVSTEP_DONE);
}

static void tbot_send(ctest_t *test, uint8_t account) {
    tbot_open(test, account);
    approval_kit_schedule(test, TBOT_CHANNEL, TBOT_SOON);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TBOT_ANSWER);
}

static void t_test_bot_every_call_names_the_key_of_the_channel(ctest_t *test) {
    for (uint8_t account = 0; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        uint32_t of_test = account == EDITORIAL_ACCOUNT_TEST ? 1u : 0u;
        tbot_send(test, account);
        tbot_calls_are(test, of_test, 1u - of_test);
        approval_kit_event(test, APPROVAL_KIT_START + TBOT_LATER_S, 1);
        approval_kit_run_to_call(test);
        CHECK(test, approval_kit_approve(test));
        approval_kit_run_to_call(test);
        tbot_calls_are(test, 2u * of_test, 2u * (1u - of_test));
        approval_kit_answer(test, TBOT_ANSWER);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        approval_kit_run_to_call(test);
        tbot_calls_are(test, 3u * of_test, 3u * (1u - of_test));
        approval_kit_answer(test, TBOT_DELETED);
    }
}

static void tbot_approved_then_marked(ctest_t *test, uint8_t before, const char *mark) {
    tbot_open(test, before);
    approval_kit_draft(test, TBOT_CHANNEL);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_tool(test, TBOT_RULE_TOOL, mark));
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    tbot_calls_are(test, 0, 0);
}

static void t_test_bot_an_approval_for_one_bot_is_none_for_the_other(ctest_t *test) {
    for (uint32_t to_live = 0; to_live < 2u; to_live++) {
        tbot_approved_then_marked(test, to_live != 0u ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE, to_live != 0u ? TBOT_OFF : TBOT_ON);
        CHECK(test, approval_kit_approve(test));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        approval_kit_run_to_call(test);
        tbot_calls_are(test, 1u - to_live, to_live);
    }
}

static void tbot_shown_then_marked(ctest_t *test, uint8_t before, const char *mark, bool in_period) {
    static const char label[] = "content_hash: ";
    char args[TBOT_ARGS];
    const char *shown;
    tbot_open(test, before);
    approval_kit_draft(test, TBOT_CHANNEL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    shown = strstr(approval_kit_reply(), label);
    CHECK(test, shown != NULL);
    if (shown == NULL) return;
    (void)snprintf(args, sizeof args, in_period ? TBOT_PERIOD : TBOT_PAIR, shown + sizeof label - 1u);
    CHECK(test, approval_kit_tool(test, TBOT_RULE_TOOL, mark));
    CHECK(test, !approval_kit_tool(test, in_period ? POSTING_TOOL_APPROVE_PERIOD : POSTING_TOOL_APPROVE, args));
    CHECK(test, approval_kit_says(TBOT_OLD_SHEET));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    tbot_calls_are(test, 0, 0);
}

static void t_test_bot_a_sheet_read_for_one_bot_approves_nothing_for_the_other(ctest_t *test) {
    for (uint32_t round = 0; round < 4u; round++) {
        bool to_live = round % 2u != 0u;
        tbot_shown_then_marked(test, to_live ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE, to_live ? TBOT_OFF : TBOT_ON, round >= 2u);
        CHECK(test, approval_kit_approve(test));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        approval_kit_run_to_call(test);
        tbot_calls_are(test, to_live ? 0u : 1u, to_live ? 1u : 0u);
    }
}

static void tbot_mark_is_kept(ctest_t *test) {
    CHECK(test, !approval_kit_tool(test, TBOT_RULE_TOOL, TBOT_OFF));
    CHECK(test, approval_kit_says("A channel keeps its bot while posts of it are under way."));
    CHECK(test, approval_kit_says("show with post_id=10000000000000000000000000000029."));
    CHECK_EQ_U64(test, posting_bench_content(approval_kit_bench())->places.channel_account[TBOT_CHANNEL - 1], EDITORIAL_ACCOUNT_TEST);
}

static void t_test_bot_the_mark_stays_from_schedule_to_the_event(ctest_t *test) {
    tbot_open(test, EDITORIAL_ACCOUNT_TEST);
    approval_kit_schedule(test, TBOT_CHANNEL, TBOT_SOON);
    tbot_mark_is_kept(test);
    approval_kit_run_to_call(test);
    tbot_mark_is_kept(test);
    approval_kit_answer(test, TBOT_ANSWER);
    tbot_mark_is_kept(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    tbot_mark_is_kept(test);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TBOT_DELETED);
    CHECK(test, approval_kit_tool(test, TBOT_RULE_TOOL, TBOT_OFF));
    tbot_calls_are(test, 2, 0);
}

static void tbot_go_to(ctest_t *test, int64_t utc) {
    ports_wall_time_t wall = {0};
    CHECK_EQ_U64(test, simclock_wall_now(&approval_kit_bench()->clock, &wall), PORTS_WALL_OK);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, (uint32_t)(utc - wall.sec)), EVSTEP_DONE);
}

static void t_test_bot_a_written_post_keeps_the_mark_after_its_time(ctest_t *test) {
    tbot_open(test, EDITORIAL_ACCOUNT_TEST);
    composed_kit_draft(test, TBOT_CHANNEL);
    CHECK_EQ_I64(test, composed_kit_picture(TBOT_PICTURE), EVSTEP_DONE);
    composed_kit_schedule(test, APPROVAL_KIT_START + 2 * TBOT_LATER_S);
    tbot_go_to(test, APPROVAL_KIT_START + TBOT_LATER_S);
    tbot_mark_is_kept(test);
    CHECK(test, approval_kit_says("1 waiting for their time.") && approval_kit_says("a post without an event has to be withdrawn."));
    tbot_go_to(test, APPROVAL_KIT_START + 2 * TBOT_LATER_S);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TBOT_ANSWER);
    tbot_mark_is_kept(test);
    CHECK(test, approval_kit_says("1 online before the event, or without an event."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TBOT_DELETED);
    CHECK(test, approval_kit_tool(test, TBOT_RULE_TOOL, TBOT_OFF));
    tbot_calls_are(test, 2, 0);
}

static void t_test_bot_a_mark_changed_in_the_log_moves_no_live_message(ctest_t *test) {
    for (uint8_t account = EDITORIAL_ACCOUNT_TEST; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        bool is_test = account == EDITORIAL_ACCOUNT_TEST;
        tbot_send(test, account);
        tbot_mark_in_the_log(test, is_test ? EDITORIAL_ACCOUNT_LIVE : EDITORIAL_ACCOUNT_TEST);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        approval_kit_run_to_call(test);
        approval_kit_restart(test);
        approval_kit_run_to_call(test);
        tbot_calls_are(test, is_test ? 1u : 0u, is_test ? 0u : 1u);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
        CHECK(test, approval_kit_says(TBOT_ALERT));
    }
}

static void t_test_bot_a_mark_changed_in_the_log_holds_a_waiting_post(ctest_t *test) {
    for (uint8_t account = EDITORIAL_ACCOUNT_TEST; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        tbot_open(test, account);
        approval_kit_schedule(test, TBOT_CHANNEL, TBOT_SOON);
        tbot_mark_in_the_log(test, account == EDITORIAL_ACCOUNT_TEST ? EDITORIAL_ACCOUNT_LIVE : EDITORIAL_ACCOUNT_TEST);
        approval_kit_run_to_call(test);
        approval_kit_restart(test);
        approval_kit_run_to_call(test);
        tbot_calls_are(test, 0, 0);
    }
}

static bool tbot_says(const char *place, const char *bot, bool is_test) {
    return approval_kit_says(place) && approval_kit_says(bot) == is_test;
}

static void t_test_bot_the_words_name_it_and_the_live_bot_stays_unnamed(ctest_t *test) {
    for (uint8_t account = EDITORIAL_ACCOUNT_TEST; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        bool is_test = account == EDITORIAL_ACCOUNT_TEST;
        tbot_open(test, account);
        approval_kit_draft(test, TBOT_CHANNEL);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        CHECK(test, tbot_says(" ch=1 ", " bot=TEST", is_test));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
        CHECK(test, tbot_says("\nplace: goes to ", ", with the TEST bot\n", is_test));
        CHECK(test, approval_kit_approve(test));
        CHECK(test, tbot_says("it goes to ", ", with the TEST bot", is_test));
    }
}

static void t_test_bot_a_channel_by_hand_names_no_bot(ctest_t *test) {
    static const uint8_t modes[] = {EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    for (uint32_t index = 0; index < sizeof modes; index++) {
        tbot_open(test, EDITORIAL_ACCOUNT_TEST);
        approval_kit_mode(test, modes[index]);
        approval_kit_draft(test, TBOT_CHANNEL);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        CHECK(test, tbot_says(" ch=1 ", " bot=TEST", false));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
        CHECK(test, tbot_says("\nplace: goes to ", "TEST bot", false));
        approval_kit_mode(test, EDITORIAL_MODE_API);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
        CHECK(test, tbot_says("\nplace: goes to ", ", with the TEST bot\n", true));
    }
}

static void t_test_bot_a_refused_key_is_named_with_the_waiting_deletion(ctest_t *test) {
    static const char refused[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";
    const e2e_answer_spec answer = {.status = 401u, .exchanged = 1u, .body = refused};
    for (uint8_t account = EDITORIAL_ACCOUNT_TEST; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        tbot_send(test, account);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        approval_kit_run_to_call(test);
        CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 3);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, tbot_says("; the deletion of the message then runs by itself", " then runs by itself (this channel posts with the test bot, ",
                              account == EDITORIAL_ACCOUNT_TEST));
    }
}

CTEST_SUITE("posting_test_bot_system",
            {"a_refused_key_is_named_with_the_waiting_deletion", t_test_bot_a_refused_key_is_named_with_the_waiting_deletion},
            {"the_words_name_it_and_the_live_bot_stays_unnamed", t_test_bot_the_words_name_it_and_the_live_bot_stays_unnamed},
            {"a_channel_by_hand_names_no_bot", t_test_bot_a_channel_by_hand_names_no_bot},
            {"every_call_names_the_key_of_the_channel", t_test_bot_every_call_names_the_key_of_the_channel},
            {"an_approval_for_one_bot_is_none_for_the_other", t_test_bot_an_approval_for_one_bot_is_none_for_the_other},
            {"a_sheet_read_for_one_bot_approves_nothing_for_the_other", t_test_bot_a_sheet_read_for_one_bot_approves_nothing_for_the_other},
            {"a_written_post_keeps_the_mark_after_its_time", t_test_bot_a_written_post_keeps_the_mark_after_its_time},
            {"the_mark_stays_from_schedule_to_the_event", t_test_bot_the_mark_stays_from_schedule_to_the_event},
            {"a_mark_changed_in_the_log_moves_no_live_message", t_test_bot_a_mark_changed_in_the_log_moves_no_live_message},
            {"a_mark_changed_in_the_log_holds_a_waiting_post", t_test_bot_a_mark_changed_in_the_log_holds_a_waiting_post})
