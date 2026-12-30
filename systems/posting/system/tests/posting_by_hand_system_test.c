#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { BY_HAND_BOT = 1, BY_HAND_PAGE = 4, BY_HAND_FLAGS = 4, BY_HAND_DAY_S = 86400, BY_HAND_LOOK_S = 601 };

typedef struct by_hand_ask {
    uint16_t tool;
    const char *args;
} by_hand_ask;

typedef struct by_hand_message {
    const char *given;
    const char *look;
    uint8_t channel;
    uint8_t reserved[7];
} by_hand_message;

static const by_hand_message BY_HAND_ON_BOT = {",\"outcome\":\"online\",\"message\":\"42\"",
                                               "ook first whether message 42 is this post", BY_HAND_BOT, {0}};
static const by_hand_message BY_HAND_ON_PAGE = {",\"outcome\":\"online\",\"message\":\"100000000001_42\"",
                                                "ook first whether message 100000000001_42 is this post", BY_HAND_PAGE, {0}};
static const char BY_HAND_EVENT[] = "{\"event_id\":\"20000000000000000000000000000029\"}";
static const by_hand_message *by_hand_told;
static uint32_t by_hand_sent;

static bool by_hand_is_a_fact(const char *place) {
    static const char *const FACTS[] = {"typed ", "corrected "};
    for (uint32_t index = 0; index < sizeof FACTS / sizeof FACTS[0]; index++) {
        size_t len = strlen(FACTS[index]);
        if (place >= approval_kit_reply() + len && memcmp(place - len, FACTS[index], len) == 0) return true;
    }
    return false;
}

static const char *by_hand_next(const char *from) {
    const char *place = strstr(from, "by hand");
    while (place != NULL && by_hand_is_a_fact(place)) place = strstr(place + 1, "by hand");
    return place;
}

static bool by_hand_line_looks(const char *place) {
    const char *line = place;
    const char *look;
    while (line > approval_kit_reply() && line[-1] != '\n') line -= 1;
    look = strstr(line, by_hand_told->look);
    return look != NULL && look < place;
}

static void by_hand_judge(ctest_t *test) {
    const char *place = by_hand_next(approval_kit_reply());
    while (place != NULL) {
        by_hand_sent += 1u;
        CHECK(test, by_hand_line_looks(place));
        if (!by_hand_line_looks(place)) (void)printf("blind: %s\n", approval_kit_reply());
        place = by_hand_next(place + 1);
    }
}

static void by_hand_pub_name(uint32_t revision, char hex[33]) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, revision, by_hand_told->channel, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
}

static bool by_hand_resolve(ctest_t *test, uint32_t revision, const char *more) {
    char args[160];
    char hex[33];
    by_hand_pub_name(revision, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void by_hand_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void by_hand_read_all(ctest_t *test) {
    static const by_hand_ask LISTS[] = {{POSTING_TOOL_ALERTS, "{}"}, {POSTING_TOOL_WAITING, "{}"}, {POSTING_TOOL_WAITING_ALL, "{}"},
                                        {POSTING_TOOL_WHERE, BY_HAND_EVENT}};
    by_hand_wait(test);
    for (uint32_t index = 0; index < sizeof LISTS / sizeof LISTS[0]; index++) {
        (void)approval_kit_tool(test, LISTS[index].tool, LISTS[index].args);
        by_hand_judge(test);
    }
    (void)approval_kit_post_tool(test, POSTING_TOOL_SHOW, "");
    by_hand_judge(test);
    CHECK(test, !approval_kit_says("gone, the message is no longer") && !approval_kit_says("needs: "));
    for (uint32_t revision = 1; revision <= approval_kit_post()->revision; revision++) {
        (void)by_hand_resolve(test, revision, "");
        by_hand_judge(test);
        (void)by_hand_resolve(test, revision, ",\"outcome\":\"not_online\"");
        by_hand_judge(test);
    }
}

static void by_hand_refused_edit(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    by_hand_judge(test);
}

static void by_hand_looks(ctest_t *test, uint32_t rounds) {
    static const e2e_answer_spec empty = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"data\":[]}"};
    for (uint32_t round = 0; round < rounds; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), BY_HAND_LOOK_S), EVSTEP_DONE);
        (void)e2e_answer_latest_go(approval_kit_bench(), &empty);
        e2e_drain_editorial(approval_kit_bench(), 3u);
    }
}

static void by_hand_lose(ctest_t *test, const by_hand_message *told, uint16_t flags) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    by_hand_told = told;
    approval_kit_open(test, told->channel, flags);
    approval_kit_schedule(test, told->channel, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    by_hand_wait(test);
}

static void by_hand_live(ctest_t *test, uint16_t flags) {
    by_hand_lose(test, &BY_HAND_ON_BOT, flags);
    CHECK(test, by_hand_resolve(test, 1u, by_hand_told->given));
    by_hand_judge(test);
    by_hand_read_all(test);
    by_hand_refused_edit(test);
}

static void by_hand_not_found(ctest_t *test) {
    by_hand_lose(test, &BY_HAND_ON_PAGE, 3);
    by_hand_looks(test, 6);
    CHECK(test, by_hand_resolve(test, 1u, by_hand_told->given));
    by_hand_judge(test);
    by_hand_looks(test, 6);
    CHECK_EQ_U64(test, pub_marks_count(posting_bench_marks(approval_kit_bench())), 1);
}

static void by_hand_new_text(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + BY_HAND_DAY_S, 1);
    by_hand_read_all(test);
    (void)approval_kit_approve(test);
    by_hand_judge(test);
    by_hand_read_all(test);
}

static void by_hand_withdraw(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing"));
}

static void by_hand_read_withdrawn(ctest_t *test) {
    by_hand_judge(test);
    by_hand_refused_edit(test);
    by_hand_read_all(test);
}

static void by_hand_taken_down(ctest_t *test) {
    by_hand_withdraw(test);
    by_hand_read_withdrawn(test);
}

static void by_hand_ends(ctest_t *test, uint32_t least) {
    CHECK(test, by_hand_sent >= least);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    by_hand_sent = 0;
}

static void t_by_hand_the_whole_life_looks_first(ctest_t *test) {
    for (uint16_t flags = 0; flags < BY_HAND_FLAGS; flags++) {
        by_hand_live(test, flags);
        by_hand_new_text(test);
        by_hand_taken_down(test);
        by_hand_ends(test, 5);
    }
}

static void t_by_hand_a_moved_channel_looks_first(ctest_t *test) {
    for (uint16_t flags = 0; flags < BY_HAND_FLAGS; flags++) {
        by_hand_live(test, flags);
        approval_kit_move_place(test);
        by_hand_new_text(test);
        by_hand_taken_down(test);
        by_hand_ends(test, 5);
    }
}

static void t_by_hand_a_removed_event_looks_first(ctest_t *test) {
    for (uint16_t flags = 0; flags < BY_HAND_FLAGS; flags++) {
        by_hand_live(test, flags);
        approval_kit_remove_event(test);
        by_hand_read_all(test);
        by_hand_ends(test, 2);
    }
}

static bool by_hand_shows(ctest_t *test, const char *words) {
    return approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(words);
}

static bool by_hand_where_says(ctest_t *test, const char *words, const char *unsaid) {
    return approval_kit_tool(test, POSTING_TOOL_WHERE, BY_HAND_EVENT) && approval_kit_says(words) && !approval_kit_says(unsaid);
}

static void t_by_hand_a_number_that_was_not_found_is_not_gone(ctest_t *test) {
    by_hand_not_found(test);
    by_hand_read_all(test);
    CHECK(test, by_hand_shows(test, "state: live, but a look did not find message 100000000001_42, a number typed by hand"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the post may be online under another number"));
    CHECK(test, by_hand_where_says(test, " not_found=1 ", " gone=1 "));
    by_hand_withdraw(test);
    CHECK(test, by_hand_shows(test, "still on the channel, but a look did not find message 100000000001_42: look first"));
    by_hand_read_withdrawn(test);
    CHECK(test, by_hand_shows(test, "state: withdrawn\n"));
    CHECK(test, by_hand_sent >= 5);
    by_hand_sent = 0;
}

static void by_hand_new_start(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + BY_HAND_DAY_S, 1);
    by_hand_wait(test);
    (void)approval_kit_approve(test);
}

static void by_hand_change_is_corrected_there(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=post_gone "));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && !approval_kit_says(" action=withdraw "));
    CHECK(test, approval_kit_says("orrect the text there by hand, then call resolve with outcome \"online\""));
}

static void t_by_hand_a_number_that_was_not_found_takes_no_post_down(ctest_t *test) {
    by_hand_lose(test, &BY_HAND_ON_PAGE, 3);
    by_hand_looks(test, 6);
    CHECK(test, by_hand_resolve(test, 1u, by_hand_told->given));
    by_hand_new_start(test);
    by_hand_wait(test);
    by_hand_looks(test, 6);
    by_hand_change_is_corrected_there(test);
    CHECK(test, approval_kit_says("if this post has another number, give resolve that number as message"));
}

static void t_by_hand_a_refused_change_names_no_edit_after_the_look(ctest_t *test) {
    static const e2e_answer_spec good = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"id\":\"100000000001\",\"post_id\":\"100000000001_42\"}"};
    static const e2e_answer_spec refused = {.status = 400u, .outcome = 0u, .exchanged = 1u, .body = "{\"error\":{\"code\":100,\"message\":\"no\"}}"};
    approval_kit_open(test, BY_HAND_PAGE, 3);
    approval_kit_schedule(test, BY_HAND_PAGE, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &good), EVSTEP_DONE);
    by_hand_wait(test);
    by_hand_new_start(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refused), EVSTEP_DONE);
    by_hand_wait(test);
    by_hand_looks(test, 12);
    by_hand_change_is_corrected_there(test);
    CHECK(test, !approval_kit_says("call edit with the new text"));
}

CTEST_SUITE("posting_by_hand",
            {"the_whole_life_looks_first", t_by_hand_the_whole_life_looks_first},
            {"a_moved_channel_looks_first", t_by_hand_a_moved_channel_looks_first},
            {"a_removed_event_looks_first", t_by_hand_a_removed_event_looks_first},
            {"a_number_that_was_not_found_is_not_gone", t_by_hand_a_number_that_was_not_found_is_not_gone},
            {"a_number_that_was_not_found_takes_no_post_down", t_by_hand_a_number_that_was_not_found_takes_no_post_down},
            {"a_refused_change_names_no_edit_after_the_look", t_by_hand_a_refused_change_names_no_edit_after_the_look})
