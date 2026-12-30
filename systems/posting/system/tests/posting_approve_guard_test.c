#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/system/tests/posting_notices_kit.h"

enum { GUARD_ARGS_MAX = 384 };

static char guard_args[GUARD_ARGS_MAX];

static void guard_ban_word(ctest_t *test, const char *word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 32u];
    uint8_t word_len = (uint8_t)strlen(word);
    editorial_rule_term added = {.term_bytes = word_len};
    memcpy(room, &added, sizeof added);
    memcpy(room + sizeof added, word, word_len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(sizeof added + word_len)),
                 EVSTEP_DONE);
}

static void guard_unban_word(ctest_t *test, const char *word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 32u];
    uint8_t word_len = (uint8_t)strlen(word);
    editorial_rule_term dropped = {.term_bytes = word_len};
    memcpy(room, &dropped, sizeof dropped);
    memcpy(room + sizeof dropped, word, word_len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_REMOVED, room,
                                          (uint32_t)(sizeof dropped + word_len)),
                 EVSTEP_DONE);
}

static void guard_draft_no_event(ctest_t *test, uint8_t channel, uint32_t number, const char *text) {
    static _Alignas(8) unsigned char room[sizeof(editorial_draft_wanted) + 64u];
    size_t len = strlen(text);
    editorial_draft_wanted draft = {.event_start_utc = APPROVAL_KIT_START + 5 * 86400, .revision = 1u,
                                    .editor = APPROVAL_KIT_PERSON, .channel = channel, .brand = 1u,
                                    .lang = {'e', 'n'}, .origin = EDITORIAL_ORIGIN_PERSON,
                                    .actor = EDITORIAL_ORIGIN_PERSON};
    uint16_t len16 = (uint16_t)len;
    memcpy(&draft.text_bytes, &len16, sizeof len16);
    posting_bench_id(draft.post_id, 0x10u, number);
    posting_bench_id(draft.event_id, 0x20u, number);
    posting_approval_mark_no_event(draft.event_id);
    memcpy(room, &draft, sizeof draft);
    memcpy(room + sizeof draft, text, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, room,
                                          (uint32_t)(sizeof draft + len)),
                 EVSTEP_DONE);
}

static void guard_hex(uint32_t number, char out[33]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, number);
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        out[idx * 2u] = digits[(post_id[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[post_id[idx] & 0x0Fu];
    }
    out[32] = '\0';
}

static void t_guard_notice_takes_and_refuses(ctest_t *test) {
    notices_kit_open(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\"}"));
    CHECK(test, strstr(approval_kit_reply(), "look at it with show, then approve it") != NULL);
    guard_ban_word(test, "dance");
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\"}"));
    CHECK(test, strstr(approval_kit_reply(), "look at it with show; approve refuses it now, and show says why") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "then approve it") == NULL);
}

static void t_guard_notice_idle_tick_emits_nothing(ctest_t *test) {
    uint32_t before;
    approval_kit_open(test, 1, 0);
    notices_kit_owner(test);
    before = approval_kit_count(EDITORIAL_NOTICE_WANTED);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60u), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_NOTICE_WANTED), before);
}

static void guard_check_has(ctest_t *test, const char *needle) {
    CHECK(test, strstr(approval_kit_reply(), needle) != NULL);
}

static void guard_check_lacks(ctest_t *test, const char *needle) {
    CHECK(test, strstr(approval_kit_reply(), needle) == NULL);
}

static void t_guard_waiting_all_and_joined_drafts(ctest_t *test) {
    char good_hex[33];
    approval_kit_open(test, 1, 0);
    notices_kit_owner(test);
    guard_draft_no_event(test, 1u, 101u, "alpha blocked");
    guard_draft_no_event(test, 1u, 102u, "beta allowed");
    guard_draft_no_event(test, 1u, 103u, "");
    guard_ban_word(test, "blocked");
    guard_hex(102u, good_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    guard_check_has(test, "drafts count=3 ");
    guard_check_has(test, "action=approve post_id=");
    guard_check_has(test, good_hex);
    guard_check_has(test, "others_refused=1");
    guard_check_has(test, "others_to_edit=1");
    guard_ban_word(test, "allowed");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    guard_check_has(test, "action=show post_id=");
    guard_check_has(test, "others_refused=2");
    guard_check_lacks(test, "action=approve");
}

static void t_guard_joined_alerts_row(ctest_t *test) {
    approval_kit_open(test, 1, 0);
    notices_kit_owner(test);
    guard_draft_no_event(test, 1u, 201u, "first blocked");
    guard_draft_no_event(test, 1u, 202u, "second allowed");
    guard_ban_word(test, "blocked");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "approve refuses 1 of them") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "approve them there") != NULL);
    guard_ban_word(test, "allowed");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "approve refuses 2 of them") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "approve them there") == NULL);
    CHECK(test, strstr(approval_kit_reply(), "do=look at waiting;") != NULL);
}

static void t_guard_edit_and_neighbour_and_reset(ctest_t *test) {
    char one_hex[33];
    char two_hex[33];
    approval_kit_open(test, 1, 0);
    guard_draft_no_event(test, 1u, 301u, "clean note");
    guard_draft_no_event(test, 1u, 302u, "banned note");
    guard_ban_word(test, "banned");
    guard_hex(301u, one_hex);
    guard_hex(302u, two_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    guard_check_has(test, one_hex);
    guard_check_has(test, two_hex);
    guard_check_has(test, "action=approve");
    guard_check_has(test, "`approve` refuses this post now");
    (void)snprintf(guard_args, sizeof guard_args, "{\"post_id\":\"%s\",\"text\":\"now banned\"}", one_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_EDIT, guard_args));
    guard_check_has(test, "look at it with show.");
    guard_check_lacks(test, "then approve");
    guard_unban_word(test, "banned");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    guard_check_lacks(test, "`approve` refuses this post now");
}

static void t_guard_compose_replace_refused(ctest_t *test) {
    char post_hex[33];
    approval_kit_open(test, 1, 0);
    CHECK(test, approval_kit_tool(test, POSTING_COMPOSE_TOOL,
                                  "{\"channel\":1,\"brand\":1,\"lang\":\"en\",\"start_utc\":1800500000,"
                                  "\"key\":\"pic-one\",\"text\":\"Hello banned\","
                                  "\"image_url\":\"https://media.example.test/one.jpg\"}"));
    guard_ban_word(test, "banned");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    {
        const char *found = strstr(approval_kit_reply(), "post ");
        CHECK(test, found != NULL);
        if (found == NULL) return;
        memcpy(post_hex, found + 5, 32u);
        post_hex[32] = '\0';
    }
    (void)snprintf(guard_args, sizeof guard_args, "{\"post_id\":\"%s\",\"image_url\":\"https://media.example.test/two.jpg\"}", post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_COMPOSE_TOOL, guard_args));
    CHECK(test, strstr(approval_kit_reply(), "`approve` refuses this post now") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "before you approve") == NULL);
}

static void t_guard_waiting_all_200_drafts(ctest_t *test) {
    approval_kit_open(test, 1, 0);
    guard_ban_word(test, "blocked");
    for (uint32_t num = 1u; num <= 200u; num++) {
        guard_draft_no_event(test, 1u, 1000u + num, (num & 1u) == 0u ? "clean item" : "blocked item");
    }
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "drafts count=200 ") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "action=approve post_id=") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "others_refused=100") != NULL);
}

static posting_approve_ask guard_ask_room;

static void t_guard_stale_mark_reset(ctest_t *test) {
    guard_ask_room.marks[0] = POSTING_APPROVE_REFUSES;
    guard_ask_room.asked_count = 7u;
    posting_approve_reset(&guard_ask_room);
    CHECK_EQ_U64(test, guard_ask_room.marks[0], POSTING_APPROVE_NOT_ASKED);
    CHECK_EQ_U64(test, guard_ask_room.asked_count, 0u);
}

static void t_guard_not_asked_fails_safe(ctest_t *test) {
    static char buf_mem[512];
    posting_view_buf buf = {.data = buf_mem, .cap = sizeof buf_mem - 1u};
    lost_words_step step = {.action = "approve", .todo = "then approve it"};
    lost_words_step guarded = posting_answer_lines_guard_draft(step, EDITORIAL_POST_DRAFT,
                                                               POSTING_ANSWER_LINES_APPROVE_NOT_ASKED, 0u);
    live_words_case live = {.reason = POSTING_ALERT_REASON_EVENT, .can_edit = 1u,
                            .post_state = EDITORIAL_POST_DRAFT, .approve_verdict = LIVE_WORDS_APPROVE_NOT_ASKED};
    need_words_drafts drafts = {.channel = 1u, .count = 2u, .can_approve = 0u, .refused = 0u};
    CHECK_EQ_STR(test, guarded.action, "show");
    CHECK_EQ_STR(test, live_words_mark(&live), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&live), "show");
    need_words_put_drafts(&buf, &drafts);
    buf_mem[buf.used] = '\0';
    CHECK(test, strstr(buf_mem, "approve them there") == NULL);
    CHECK(test, strstr(buf_mem, "do=look at waiting;") != NULL);
    CHECK_EQ_U64(test, posting_facts_may_approve(NULL, NULL), POSTING_APPROVE_NOT_ASKED);
}

CTEST_SUITE("posting_approve_guard",
            {"notice_takes_and_refuses", t_guard_notice_takes_and_refuses},
            {"notice_idle_tick_emits_nothing", t_guard_notice_idle_tick_emits_nothing},
            {"waiting_all_and_joined_drafts", t_guard_waiting_all_and_joined_drafts},
            {"joined_alerts_row", t_guard_joined_alerts_row},
            {"edit_and_neighbour_and_reset", t_guard_edit_and_neighbour_and_reset},
            {"compose_replace_refused", t_guard_compose_replace_refused},
            {"waiting_all_200_drafts", t_guard_waiting_all_200_drafts},
            {"stale_mark_reset", t_guard_stale_mark_reset},
            {"not_asked_fails_safe", t_guard_not_asked_fails_safe})
