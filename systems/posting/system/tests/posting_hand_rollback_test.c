#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { ROLLBACK_BOT = 1, ROLLBACK_CAN_BOTH = 3, ROLLBACK_NOW = POSTING_BENCH_START_UTC + 50, ROLLBACK_LATER = POSTING_BENCH_START_UTC + 900,
       ROLLBACK_CHANNEL_TOOL = 10, ROLLBACK_DESC_TOOL = 11, ROLLBACK_RULE_TOOL = 18 };

static const char ROLLBACK_WHERE[] = "{\"event_id\":\"20000000000000000000000000000029\"}";
static const char ROLLBACK_LIVE[] = " post=10000000000000000000000000000029 rev=1 post_state=live ";
static const char ROLLBACK_TEST_ON[] = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}";
static const char ROLLBACK_TEST_OFF[] = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":false}";

static void rollback_owner(ctest_t *test) {
    static const char email[] = "owner@example.test";
    static _Alignas(8) unsigned char room[sizeof(people_added) + sizeof(people_owners_seeded) + sizeof email];
    const people_added person = {.person = APPROVAL_KIT_PERSON, .email_bytes = sizeof email - 1u};
    const people_owners_seeded owners = {.count = 1, .email_1_bytes = sizeof email - 1u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, email, sizeof email - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                            (uint32_t)(sizeof person + sizeof email - 1u)), EVSTEP_DONE);
    memcpy(room, &owners, sizeof owners);
    memcpy(room + sizeof owners, email, sizeof email - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                            (uint32_t)(sizeof owners + sizeof email - 1u)), EVSTEP_DONE);
}

static void rollback_open(ctest_t *test, int64_t due_utc) {
    approval_kit_open(test, ROLLBACK_BOT, ROLLBACK_CAN_BOTH);
    rollback_owner(test);
    if (due_utc != 0) approval_kit_schedule(test, ROLLBACK_BOT, due_utc);
}

static bool rollback_setting(ctest_t *test, uint8_t mode) {
    char args[96];
    (void)snprintf(args, sizeof args, "{\"channel\":1,\"mode\":%u,\"enabled\":true,\"lang_count\":1,\"name\":\"chan\"}", (unsigned)mode);
    return approval_kit_tool(test, ROLLBACK_CHANNEL_TOOL, args);
}

static bool rollback_desc(ctest_t *test, uint8_t mode) {
    char args[420];
    (void)snprintf(args, sizeof args, "{\"channel\":1,\"mode\":%u,\"outcome_class\":2,\"service\":%u,\"enabled\":true,\"image_rule\":3,"
                                      "\"image_max\":4,\"flags\":3,\"media_formats\":1,\"text_max_chars\":2200,\"caption_max_chars\":1024,"
                                      "\"image_max_bytes\":5242880,\"sched_max_s\":86400,\"langs\":[\"en\"],\"name\":\"chan\"}",
                   (unsigned)mode, mode == EDITORIAL_MODE_API ? 1u : 0u);
    return approval_kit_tool(test, ROLLBACK_DESC_TOOL, args);
}

static bool rollback_online(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    char args[96];
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, ROLLBACK_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"online\"}", hex);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void t_hand_rollback_both_sides_can_say_by_hand_or_desk(ctest_t *test) {
    for (uint8_t mode = EDITORIAL_MODE_MANUAL; mode <= EDITORIAL_MODE_DESK; mode++) {
        rollback_open(test, 0);
        CHECK(test, rollback_setting(test, mode) && approval_kit_says("Only the setting of the channel says so"));
        CHECK(test, rollback_desc(test, mode) && !approval_kit_says("Only the "));
        CHECK(test, approval_kit_says(mode == EDITORIAL_MODE_DESK ? "Mode that counts: desk" : "Mode that counts: by hand"));
    }
}

static void rollback_only_where_names_it(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("action=resolve"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("10000000000000000000000000000029"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE, ROLLBACK_WHERE) && approval_kit_says(ROLLBACK_LIVE));
}

static void t_hand_rollback_only_where_finds_a_post_closed_as_online(ctest_t *test) {
    rollback_open(test, ROLLBACK_NOW);
    CHECK(test, rollback_setting(test, EDITORIAL_MODE_MANUAL));
    for (uint32_t turn = 0; turn < 4u; turn++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("action=resolve pub_id="));
    CHECK(test, rollback_online(test));
    rollback_only_where_names_it(test);
}

static void rollback_test_bot_refuses(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, ROLLBACK_RULE_TOOL, ROLLBACK_TEST_ON));
    approval_kit_schedule(test, ROLLBACK_BOT, ROLLBACK_LATER);
    CHECK(test, !rollback_desc(test, EDITORIAL_MODE_MANUAL) && approval_kit_says("with kind test_account and enabled=false"));
    CHECK(test, !approval_kit_tool(test, ROLLBACK_RULE_TOOL, ROLLBACK_TEST_OFF) && approval_kit_says("Withdraw them"));
}

static void t_hand_rollback_the_test_bot_goes_before_the_descriptor(ctest_t *test) {
    rollback_open(test, 0);
    rollback_test_bot_refuses(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_tool(test, ROLLBACK_RULE_TOOL, ROLLBACK_TEST_OFF) && rollback_desc(test, EDITORIAL_MODE_MANUAL));
    CHECK(test, !approval_kit_tool(test, ROLLBACK_RULE_TOOL, ROLLBACK_TEST_ON) && approval_kit_says("only a Telegram channel (mode 1, service 1)"));
    CHECK(test, rollback_desc(test, EDITORIAL_MODE_API) && approval_kit_tool(test, ROLLBACK_RULE_TOOL, ROLLBACK_TEST_ON));
}

CTEST_SUITE("posting_hand_rollback",
            {"both_sides_can_say_by_hand_or_desk", t_hand_rollback_both_sides_can_say_by_hand_or_desk},
            {"only_where_finds_a_post_closed_as_online", t_hand_rollback_only_where_finds_a_post_closed_as_online},
            {"the_test_bot_goes_before_the_descriptor", t_hand_rollback_the_test_bot_goes_before_the_descriptor})
