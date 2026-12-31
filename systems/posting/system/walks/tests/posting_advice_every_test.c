#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_SINGLE_ACTS[] = "clfxvbaerwpmRHPkzCDTOSYVdGUqJF";

static void advice_followed_log(ctest_t *test, const advice_context *context,
                                uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "ADVICE[%u] hist='%s' delay=%u setup=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->setup, (unsigned)context->tool, detail);
}

static const advice_report_ops advice_followed_log_ops = {.report = advice_followed_log};

static void t_advice_leads_cover_known_sentences(ctest_t *test) {
    static const char *const KNOWN[] = {
        "do=look at it with show, then approve it and schedule it again",
        "To post it after all, call edit, then approve, then schedule.",
        "Nothing goes out before it is approved: call show, then approve.",
        "Wait a minute, then call waiting: it names the next step.",
        "next: show the post, then approve it with the content hash shown",
        "do: correct the text there by hand, then call resolve with outcome \"online\""
    };
    for (size_t index = 0u; index < sizeof KNOWN / sizeof KNOWN[0]; index++) {
        CHECK(test, advice_leads_match(KNOWN[index]));
    }
    CHECK(test, !advice_leads_match("brand new phrasing: invoke something"));
    CHECK(test, advice_needs_lead_check("brand new phrasing: call edit now"));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
}

static void t_advice_unknown_lead_is_reported(ctest_t *test) {
    static advice_context context;
    memset(&context, 0, sizeof context);
    advice_stats_reset();
    advice_set_reporter(&advice_followed_log_ops);
    advice_check_reply(test, &context, "brand new phrasing: call edit now\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "unknown_lead_is_reported");
}

static void t_advice_unhandled_sentence_is_reported(ctest_t *test) {
    static advice_context context;
    memset(&context, 0, sizeof context);
    advice_stats_reset();
    advice_set_reporter(&advice_followed_log_ops);
    advice_check_reply(test, &context, "do=mysterious step with no known verb\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "unhandled_sentence_is_reported");
}

static void t_advice_split_and_parse_every_kind(ctest_t *test) {
    static advice_way ways[ADVICE_MAX_WAYS];
    static advice_way parsed;
    size_t count = 0u;
    CHECK(test, advice_split_ways("call withdraw; or call resolve with outcome not_online", ways, &count));
    CHECK_EQ_U64(test, count, 2u);
    CHECK(test, advice_parse_way("delete it there by hand, then call resolve with outcome not_online",
                                 "pub 0123456789abcdef0123456789abcdef", &parsed));
    CHECK(test, parsed.count >= 2u);
    CHECK_EQ_U64(test, parsed.steps[0].kind, ADVICE_STEP_HAND_DELETE);
    CHECK_EQ_U64(test, parsed.steps[1].kind, ADVICE_STEP_RESOLVE);
    CHECK(test, advice_parse_way("set it with route_ids_set, then compose", "", &parsed));
    CHECK_EQ_U64(test, parsed.steps[0].kind, ADVICE_STEP_ROUTE_IDS);
    CHECK_EQ_U64(test, parsed.steps[1].kind, ADVICE_STEP_COMPOSE);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "split_and_parse_every_kind");
}

static void t_advice_negated_call_is_not_played(ctest_t *test) {
    static advice_way parsed;
    CHECK(test, advice_parse_way("do not call withdraw, it takes down the new text", "", &parsed));
    CHECK_EQ_U64(test, parsed.unplayable, 1u);
    CHECK(test, advice_parse_way("withdraw would take back the post that is online", "", &parsed));
    CHECK_EQ_U64(test, parsed.unplayable, 1u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "negated_call_is_not_played");
}

typedef struct advice_slice {
    const char *start;
    const char *case_name;
    size_t from;
    size_t end;
} advice_slice;

static void advice_run_one_slice(ctest_t *test, const advice_slice *slice) {
    const char *start = slice->start;
    char history[8];
    advice_stats_reset();
    advice_set_reporter(&advice_followed_log_ops);
    if (slice->from == 0u) {
        advice_check_history(test, start, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, start, 5u, ADVICE_SETUP_PLAIN);
    }
    for (size_t act = slice->from; act < slice->end && ADVICE_SINGLE_ACTS[act] != '\0'; act++) {
        (void)snprintf(history, sizeof history, "%s%c", start, ADVICE_SINGLE_ACTS[act]);
        advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, history, 5u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, slice->case_name);
}

static void t_advice_singles_base_head(ctest_t *test) {
    static const advice_slice slice = {.start = "", .case_name = "singles_base_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_base_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "", .case_name = "singles_base_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_hand_head(ctest_t *test) {
    static const advice_slice slice = {.start = "h", .case_name = "singles_hand_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_hand_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "h", .case_name = "singles_hand_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_later_head(ctest_t *test) {
    static const advice_slice slice = {.start = "Z", .case_name = "singles_later_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_later_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "Z", .case_name = "singles_later_tail", .from = 15u, .end = 24u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_later_tail_last(ctest_t *test) {
    static const advice_slice slice = {.start = "Z", .case_name = "singles_later_tail_last", .from = 24u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_no_event_head(ctest_t *test) {
    static const advice_slice slice = {.start = "n", .case_name = "singles_no_event_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_no_event_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "n", .case_name = "singles_no_event_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_week_head(ctest_t *test) {
    static const advice_slice slice = {.start = "W", .case_name = "singles_week_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_week_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "W", .case_name = "singles_week_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_week_none_head(ctest_t *test) {
    static const advice_slice slice = {.start = "Q", .case_name = "singles_week_none_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_week_none_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "Q", .case_name = "singles_week_none_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_twin_head(ctest_t *test) {
    static const advice_slice slice = {.start = "2", .case_name = "singles_twin_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_twin_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "2", .case_name = "singles_twin_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_google_head(ctest_t *test) {
    static const advice_slice slice = {.start = "3", .case_name = "singles_google_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_google_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "3", .case_name = "singles_google_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_facebook_head(ctest_t *test) {
    static const advice_slice slice = {.start = "4", .case_name = "singles_facebook_head", .from = 0u, .end = 15u};
    advice_run_one_slice(test, &slice);
}
static void t_advice_singles_facebook_tail(ctest_t *test) {
    static const advice_slice slice = {.start = "4", .case_name = "singles_facebook_tail", .from = 15u, .end = 32u};
    advice_run_one_slice(test, &slice);
}

static void t_advice_rules_in_name_and_price(ctest_t *test) {
    static const char *const HISTORIES[] = {"", "h", "Z", "l", "hl", "Zl"};
    advice_stats_reset();
    advice_set_reporter(&advice_followed_log_ops);
    for (size_t index = 0u; index < sizeof HISTORIES / sizeof HISTORIES[0]; index++) {
        advice_check_history(test, HISTORIES[index], 0u, ADVICE_SETUP_NAME_TERM);
        advice_check_history(test, HISTORIES[index], 5u, ADVICE_SETUP_NAME_PRICE);
        advice_check_history(test, HISTORIES[index], 5u, ADVICE_SETUP_TEXT_PRICE);
    }
    CHECK(test, advice_stats_get()->histories > 10u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "rules_in_name_and_price");
}

static void t_advice_rule_sentence_names_edit(ctest_t *test) {
    advice_case_mark();
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    editorial_rule_term term = {.term_bytes = 5u};
    CHECK(test, walk_play(test, "Z"));
    memcpy(room, &term, sizeof term);
    memcpy(room + sizeof term, "dance", 5u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED,
                                          room, (uint32_t)(sizeof term + 5u)), EVSTEP_DONE);
    walk_pass(5u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("with edit"));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "rule_sentence_names_edit");
}

static void t_advice_stale_edit_refusal_caught(ctest_t *test) {
    static advice_context context = {.history = "", .delay_s = 0u, .tool = POSTING_TOOL_SHOW,
                                     .setup = ADVICE_SETUP_PLAIN};
    advice_stats_reset();
    advice_set_reporter(&advice_followed_log_ops);
    advice_check_reply(test, &context,
                       "do=call edit, then approve, then schedule\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "stale_edit_refusal_caught");
}

static void t_advice_renamed_post_advice_works(ctest_t *test) {
    advice_case_mark();
    CHECK(test, walk_play(test, "R"));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("call edit, then approve, then schedule."));
    CHECK(test, !approval_kit_says("approve it again"));
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, walk_act(test, 'a'));
    CHECK(test, walk_act(test, 'p'));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "renamed_post_advice_works");
}

static void t_advice_stale_post_edit_is_open(ctest_t *test) {
    advice_case_mark();
    CHECK(test, walk_play(test, "Zq"));
    walk_pass(5u);
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, walk_act(test, 'a'));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "stale_post_edit_is_open");
}

CTEST_SUITE("posting_advice_every",
            {"leads_cover_known_sentences", t_advice_leads_cover_known_sentences},
            {"unknown_lead_is_reported", t_advice_unknown_lead_is_reported},
            {"unhandled_sentence_is_reported", t_advice_unhandled_sentence_is_reported},
            {"split_and_parse_every_kind", t_advice_split_and_parse_every_kind},
            {"negated_call_is_not_played", t_advice_negated_call_is_not_played},
            {"singles_base_head", t_advice_singles_base_head},
            {"singles_base_tail", t_advice_singles_base_tail},
            {"singles_hand_head", t_advice_singles_hand_head},
            {"singles_hand_tail", t_advice_singles_hand_tail},
            {"singles_later_head", t_advice_singles_later_head},
            {"singles_later_tail", t_advice_singles_later_tail},
            {"singles_later_tail_last", t_advice_singles_later_tail_last},
            {"singles_no_event_head", t_advice_singles_no_event_head},
            {"singles_no_event_tail", t_advice_singles_no_event_tail},
            {"singles_week_head", t_advice_singles_week_head},
            {"singles_week_tail", t_advice_singles_week_tail},
            {"singles_week_none_head", t_advice_singles_week_none_head},
            {"singles_week_none_tail", t_advice_singles_week_none_tail},
            {"singles_twin_head", t_advice_singles_twin_head},
            {"singles_twin_tail", t_advice_singles_twin_tail},
            {"singles_google_head", t_advice_singles_google_head},
            {"singles_google_tail", t_advice_singles_google_tail},
            {"singles_facebook_head", t_advice_singles_facebook_head},
            {"singles_facebook_tail", t_advice_singles_facebook_tail},
            {"rules_in_name_and_price", t_advice_rules_in_name_and_price},
            {"rule_sentence_names_edit", t_advice_rule_sentence_names_edit},
            {"renamed_post_advice_works", t_advice_renamed_post_advice_works},
            {"stale_post_edit_is_open", t_advice_stale_post_edit_is_open},
            {"stale_edit_refusal_caught", t_advice_stale_edit_refusal_caught})
