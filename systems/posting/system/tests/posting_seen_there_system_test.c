#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    SEEN_THERE_GOOGLE = 3,
    SEEN_THERE_CAN_BOTH = 3,
    SEEN_THERE_SOON = POSTING_BENCH_START_UTC + 50,
    SEEN_THERE_LOOK_S = 900
};

static const char SEEN_THERE_LIVE[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";
static const char SEEN_THERE_LEAVING[] = "Nothing changed: this post was withdrawn, and Simple is still deleting its message from the channel";
static uint8_t seen_there_pub[EDITORIAL_ID_BYTES];

static uint32_t seen_there_calls(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t total = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (rec.head.kind == CHANNELS_OUTCALL_WANT && rec.head.len >= sizeof(outcall_want)) {
            outcall_want want;
            memcpy(&want, rec.payload, sizeof want);
            total += want.operation == operation ? 1u : 0u;
        }
        offset += rec.size;
    }
    return total;
}

static void seen_there_answer(ctest_t *test, uint16_t status, const char *body) {
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void seen_there_look(ctest_t *test, uint16_t status) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), SEEN_THERE_LOOK_S), EVSTEP_DONE);
    seen_there_answer(test, status, "{}");
}

static void seen_there_open_missing(ctest_t *test) {
    approval_kit_open(test, SEEN_THERE_GOOGLE, SEEN_THERE_CAN_BOTH);
    approval_kit_schedule(test, SEEN_THERE_GOOGLE, SEEN_THERE_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, SEEN_THERE_LIVE);
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, SEEN_THERE_GOOGLE, seen_there_pub));
    seen_there_look(test, 404u);
    seen_there_look(test, 404u);
    seen_there_look(test, 503u);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_GONE), 1u);
}

static bool seen_there_resolve(ctest_t *test, const char *outcome) {
    static const char digits[] = "0123456789abcdef";
    char args[96] = "{\"pub_id\":\"";
    size_t used = strlen(args);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        args[used++] = digits[seen_there_pub[index] >> 4];
        args[used++] = digits[seen_there_pub[index] & 15u];
    }
    if (outcome[0] == '\0') (void)snprintf(args + used, sizeof args - used, "\"}");
    else (void)snprintf(args + used, sizeof args - used, "\",\"outcome\":\"%s\"}", outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool seen_there_withdraw(ctest_t *test) { return approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"); }

static bool seen_there_edit(ctest_t *test) { return approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A new text\""); }

static void seen_there_let_delete(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_DELETE), 1u);
}

static void seen_there_try_to_send(ctest_t *test) {
    (void)approval_kit_approve(test);
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    approval_kit_run_to_call(test);
}

static void t_seen_there_no_word_while_the_deletion_waits(ctest_t *test) {
    for (uint32_t restarts = 0; restarts < 2u; restarts++) {
        uint32_t live;
        seen_there_open_missing(test);
        live = approval_kit_count(EDITORIAL_PUB_LIVE);
        CHECK(test, seen_there_withdraw(test) && seen_there_edit(test));
        CHECK(test, !seen_there_resolve(test, "online") && approval_kit_says(SEEN_THERE_LEAVING));
        seen_there_let_delete(test);
        if (restarts != 0u) approval_kit_restart(test);
        CHECK(test, !seen_there_resolve(test, "online"));
        CHECK(test, seen_there_resolve(test, "not_online") == (restarts != 0u));
        CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), live);
        CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 1u);
    }
}

static void seen_there_word_then_not_found(ctest_t *test) {
    seen_there_open_missing(test);
    CHECK(test, seen_there_resolve(test, "online") && approval_kit_says("Noted, on the word of person 20: the message is online."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("but person 20 saw it online, said on "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("but person 20 saw it online, said on "));
    CHECK(test, seen_there_withdraw(test));
    seen_there_let_delete(test);
}

static void seen_there_read(ctest_t *test, char hash[65]) {
    static const char label[] = "content_hash: ";
    const char *found;
    hash[0] = '\0';
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found != NULL) (void)snprintf(hash, 65, "%.64s", found + strlen(label));
}

static void seen_there_old_yes_in_period(ctest_t *test, const char *hash) {
    const uint32_t approved = approval_kit_count(EDITORIAL_POST_APPROVED);
    char args[256];
    (void)snprintf(args, sizeof args,
                   "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%s\"}]}",
                   APPROVAL_KIT_EVENT, hash);
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), approved);
}

static void t_seen_there_an_old_yes_for_the_week_sends_nothing(ctest_t *test) {
    char hash[65];
    seen_there_open_missing(test);
    CHECK(test, seen_there_resolve(test, "online") && seen_there_edit(test));
    seen_there_read(test, hash);
    CHECK(test, seen_there_withdraw(test));
    seen_there_let_delete(test);
    seen_there_old_yes_in_period(test, hash);
    seen_there_answer(test, 404u, "{}");
    seen_there_old_yes_in_period(test, hash);
    approval_kit_restart(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A third text\""));
    seen_there_old_yes_in_period(test, hash);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 1u);
}

static void seen_there_check_held(ctest_t *test, bool is_known) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("not_online"));
    CHECK(test, seen_there_edit(test) == is_known);
    seen_there_try_to_send(test);
    CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 1u);
}

static void t_seen_there_not_found_is_not_gone(ctest_t *test) {
    for (uint32_t restarts = 0; restarts < 4u; restarts++) {
        seen_there_word_then_not_found(test);
        if ((restarts & 1u) != 0u) approval_kit_restart(test);
        if ((restarts & 1u) == 0u) seen_there_answer(test, 404u, "{}");
        if (restarts == 2u) approval_kit_restart(test);
        seen_there_check_held(test, (restarts & 1u) == 0u);
        CHECK(test, !seen_there_resolve(test, "online"));
        seen_there_try_to_send(test);
        CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 1u);
        CHECK(test, seen_there_resolve(test, "not_online"));
        if ((restarts & 1u) != 0u) CHECK(test, seen_there_edit(test));
        seen_there_try_to_send(test);
        CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 2u);
    }
}

static const char SEEN_THERE_NOT_FOUND[] =
    "the channel does not find this message, but a person saw it: look there";
static char seen_there_alerts_before[4096];
static char seen_there_show_before[4096];
static char seen_there_waiting_before[4096];
static char seen_there_all_before[4096];
static char seen_there_resolve_before[4096];

static void seen_there_keep(char dest[4096]) {
    (void)snprintf(dest, 4096, "%s", approval_kit_reply());
}

static void seen_there_check_one(ctest_t *test, uint16_t tool, char dest[4096], bool save) {
    CHECK(test, approval_kit_tool(test, tool, "{}") && approval_kit_says(SEEN_THERE_NOT_FOUND));
    if (save) seen_there_keep(dest);
    else CHECK_EQ_STR(test, approval_kit_reply(), dest);
}

static void seen_there_check_texts(ctest_t *test, bool save) {
    seen_there_check_one(test, POSTING_TOOL_ALERTS, seen_there_alerts_before, save);
    CHECK(test, !approval_kit_says("old post remains live"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(SEEN_THERE_NOT_FOUND));
    if (save) seen_there_keep(seen_there_show_before);
    else CHECK_EQ_STR(test, approval_kit_reply(), seen_there_show_before);
    seen_there_check_one(test, POSTING_TOOL_WAITING, seen_there_waiting_before, save);
    seen_there_check_one(test, POSTING_TOOL_WAITING_ALL, seen_there_all_before, save);
    CHECK(test, seen_there_resolve(test, "") && approval_kit_says(SEEN_THERE_NOT_FOUND) &&
                    !approval_kit_says("refused to delete"));
    if (save) seen_there_keep(seen_there_resolve_before);
    else CHECK_EQ_STR(test, approval_kit_reply(), seen_there_resolve_before);
}

static void t_seen_there_all_views_say_not_found_and_survive_restart(ctest_t *test) {
    seen_there_word_then_not_found(test);
    seen_there_answer(test, 404u, "{}");
    seen_there_check_texts(test, true);
    approval_kit_restart(test);
    seen_there_check_texts(test, false);
    CHECK(test, !seen_there_resolve(test, "online"));
    CHECK(test, approval_kit_says(SEEN_THERE_NOT_FOUND) && !approval_kit_says("refused to delete"));
    CHECK(test, seen_there_resolve(test, "not_online"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_seen_there_a_deletion_that_is_done_needs_no_word(ctest_t *test) {
    seen_there_word_then_not_found(test);
    seen_there_answer(test, 200u, "{}");
    CHECK(test, seen_there_edit(test));
    seen_there_try_to_send(test);
    CHECK_EQ_U64(test, seen_there_calls(CHANNELS_OP_SEND), 2u);
}

CTEST_SUITE("posting_seen_there", {"no_word_while_the_deletion_waits", t_seen_there_no_word_while_the_deletion_waits},
            {"not_found_is_not_gone", t_seen_there_not_found_is_not_gone},
            {"all_views_say_not_found_and_survive_restart", t_seen_there_all_views_say_not_found_and_survive_restart},
            {"an_old_yes_for_the_week_sends_nothing", t_seen_there_an_old_yes_for_the_week_sends_nothing},
            {"a_deletion_that_is_done_needs_no_word", t_seen_there_a_deletion_that_is_done_needs_no_word})
