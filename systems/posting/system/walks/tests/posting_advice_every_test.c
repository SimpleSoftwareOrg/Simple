#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_SINGLE_ACTS[] = "clfxvbaerwpmRHPkzCDTOSYVdGUqJF";

static const advice_known_row ADVICE_KNOWN_WRONG[] = {
    {.history = "", .delay_s = 5u, .tool = POSTING_TOOL_EDIT, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "schedule", .needle = "not certain yet",
     .place = "systems/posting/editorial/approval_words/src/approval_online.c:187"},
    {.history = "c", .delay_s = 0u, .tool = POSTING_TOOL_EDIT, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "schedule", .needle = "not certain yet",
     .place = "systems/posting/editorial/approval_words/src/approval_online.c:187"},
    {.history = "H", .delay_s = 0u, .tool = POSTING_TOOL_REJECT, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "not published",
     .place = "systems/posting/editorial/posts_checks/src/posts_checks.c:245"},
    {.history = "H", .delay_s = 0u, .tool = POSTING_TOOL_SCHEDULE, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "not published",
     .place = "systems/posting/editorial/approval_words/src/approval_words.c:14"},
    {.history = "V", .delay_s = 0u, .tool = POSTING_TOOL_SCHEDULE, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "approved already",
     .place = "systems/posting/editorial/approval_words/src/approval_words.c:32"},
    {.history = "d", .delay_s = 0u, .tool = POSTING_TOOL_SCHEDULE, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "approved already",
     .place = "systems/posting/editorial/approval_words/src/approval_words.c:32"},
    {.history = "O", .delay_s = 0u, .tool = POSTING_TOOL_EDIT, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "approve refused",
     .place = "systems/posting/editorial/approval_words/src/approval_online.c:187"},
    {.history = "T", .delay_s = 0u, .tool = POSTING_TOOL_EDIT, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "approve refused",
     .place = "systems/posting/editorial/approval_words/src/approval_online.c:187"},
    {.history = "ZVqq", .delay_s = 5u, .tool = POSTING_TOOL_ALERTS, .kind = ADVICE_FIND_REFUSED,
     .setup = ADVICE_SETUP_PLAIN, .step_name = "approve", .needle = "club's list",
     .place = "systems/posting/editorial/lost_words/src/lost_words.c:152"}
};

static const size_t ADVICE_KNOWN_TOTAL = sizeof ADVICE_KNOWN_WRONG / sizeof ADVICE_KNOWN_WRONG[0];

static void advice_followed_log(ctest_t *test, const advice_context *context,
                                uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "ADVICE[%u] hist='%s' delay=%u setup=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->setup, (unsigned)context->tool, detail);
}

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
}

static void t_advice_unknown_lead_is_reported(ctest_t *test) {
    static advice_context context;
    memset(&context, 0, sizeof context);
    advice_stats_reset();
    advice_set_known_table(NULL, 0u);
    advice_set_reporter(advice_followed_log);
    advice_check_reply(test, &context, "brand new phrasing: call edit now\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
}

static void t_advice_unhandled_sentence_is_reported(ctest_t *test) {
    static advice_context context;
    memset(&context, 0, sizeof context);
    advice_stats_reset();
    advice_set_known_table(NULL, 0u);
    advice_set_reporter(advice_followed_log);
    advice_check_reply(test, &context, "do=mysterious step with no known verb\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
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
}

static void t_advice_negated_call_is_not_played(ctest_t *test) {
    static advice_way parsed;
    CHECK(test, advice_parse_way("do not call withdraw, it takes down the new text", "", &parsed));
    CHECK_EQ_U64(test, parsed.unplayable, 1u);
    CHECK(test, advice_parse_way("withdraw would take back the post that is online", "", &parsed));
    CHECK_EQ_U64(test, parsed.unplayable, 1u);
}

static void advice_run_one_slice(ctest_t *test, const char *start, size_t from, size_t end) {
    char history[8];
    advice_stats_reset();
    advice_set_known_table(ADVICE_KNOWN_WRONG, ADVICE_KNOWN_TOTAL);
    advice_set_reporter(advice_followed_log);
    if (from == 0u) {
        advice_check_history(test, start, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, start, 5u, ADVICE_SETUP_PLAIN);
    }
    for (size_t act = from; act < end && ADVICE_SINGLE_ACTS[act] != '\0'; act++) {
        (void)snprintf(history, sizeof history, "%s%c", start, ADVICE_SINGLE_ACTS[act]);
        advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, history, 5u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
}

static void advice_run_one_start(ctest_t *test, const char *start) {
    advice_run_one_slice(test, start, 0u, 32u);
}

static void t_advice_singles_base(ctest_t *test) { advice_run_one_start(test, ""); }
static void t_advice_singles_hand(ctest_t *test) { advice_run_one_start(test, "h"); }
static void t_advice_singles_later_head(ctest_t *test) { advice_run_one_slice(test, "Z", 0u, 15u); }
static void t_advice_singles_later_tail(ctest_t *test) { advice_run_one_slice(test, "Z", 15u, 32u); }
static void t_advice_singles_no_event(ctest_t *test) { advice_run_one_start(test, "n"); }
static void t_advice_singles_week(ctest_t *test) { advice_run_one_start(test, "W"); }
static void t_advice_singles_week_none(ctest_t *test) { advice_run_one_start(test, "Q"); }
static void t_advice_singles_twin_head(ctest_t *test) { advice_run_one_slice(test, "2", 0u, 15u); }
static void t_advice_singles_twin_tail(ctest_t *test) { advice_run_one_slice(test, "2", 15u, 32u); }
static void t_advice_singles_google(ctest_t *test) { advice_run_one_start(test, "3"); }
static void t_advice_singles_facebook(ctest_t *test) { advice_run_one_start(test, "4"); }

static void t_advice_known_wrong_all_reproduce(ctest_t *test) {
    advice_stats_reset();
    advice_set_known_table(ADVICE_KNOWN_WRONG, ADVICE_KNOWN_TOTAL);
    advice_clear_known_hits();
    advice_set_reporter(advice_followed_log);
    for (size_t index = 0u; index < ADVICE_KNOWN_TOTAL; index++) {
        advice_check_history(test, ADVICE_KNOWN_WRONG[index].history,
                             ADVICE_KNOWN_WRONG[index].delay_s,
                             ADVICE_KNOWN_WRONG[index].setup);
    }
    for (size_t index = 0u; index < ADVICE_KNOWN_TOTAL; index++) {
        if (advice_known_hit_count(index) == 0u) {
            (void)fprintf(stderr, "KNOWN_WRONG_FIXED[%zu]: hist='%s' delay=%u tool=%u\n",
                          index, ADVICE_KNOWN_WRONG[index].history,
                          (unsigned)ADVICE_KNOWN_WRONG[index].delay_s,
                          (unsigned)ADVICE_KNOWN_WRONG[index].tool);
        }
        CHECK(test, advice_known_hit_count(index) > 0u);
    }
    advice_set_reporter(NULL);
}

static void t_advice_rules_in_name_and_price(ctest_t *test) {
    static const char *const HISTORIES[] = {"", "h", "Z", "l", "hl", "Zl"};
    advice_stats_reset();
    advice_set_known_table(ADVICE_KNOWN_WRONG, ADVICE_KNOWN_TOTAL);
    advice_set_reporter(advice_followed_log);
    for (size_t index = 0u; index < sizeof HISTORIES / sizeof HISTORIES[0]; index++) {
        advice_check_history(test, HISTORIES[index], 0u, ADVICE_SETUP_NAME_TERM);
        advice_check_history(test, HISTORIES[index], 5u, ADVICE_SETUP_NAME_PRICE);
        advice_check_history(test, HISTORIES[index], 5u, ADVICE_SETUP_TEXT_PRICE);
    }
    CHECK(test, advice_stats_get()->histories > 10u);
    advice_set_reporter(NULL);
}

static void t_advice_rule_sentence_names_edit(ctest_t *test) {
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
}

static void t_advice_stale_edit_refusal_caught(ctest_t *test) {
    static advice_context context = {.history = "", .delay_s = 0u, .tool = POSTING_TOOL_SHOW,
                                     .setup = ADVICE_SETUP_PLAIN};
    advice_stats_reset();
    advice_set_known_table(NULL, 0u);
    advice_set_reporter(advice_followed_log);
    advice_check_reply(test, &context,
                       "do=call edit, then approve, then schedule\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
}

static void t_advice_renamed_post_advice_works(ctest_t *test) {
    CHECK(test, walk_play(test, "R"));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("call edit, then approve, then schedule."));
    CHECK(test, !approval_kit_says("approve it again"));
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, walk_act(test, 'a'));
    CHECK(test, walk_act(test, 'p'));
}

static void t_advice_stale_post_edit_is_open(ctest_t *test) {
    CHECK(test, walk_play(test, "Zq"));
    walk_pass(5u);
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, walk_act(test, 'a'));
}

CTEST_SUITE("posting_advice_every",
            {"leads_cover_known_sentences", t_advice_leads_cover_known_sentences},
            {"unknown_lead_is_reported", t_advice_unknown_lead_is_reported},
            {"unhandled_sentence_is_reported", t_advice_unhandled_sentence_is_reported},
            {"split_and_parse_every_kind", t_advice_split_and_parse_every_kind},
            {"negated_call_is_not_played", t_advice_negated_call_is_not_played},
            {"singles_base", t_advice_singles_base},
            {"singles_hand", t_advice_singles_hand},
            {"singles_later_head", t_advice_singles_later_head},
            {"singles_later_tail", t_advice_singles_later_tail},
            {"singles_no_event", t_advice_singles_no_event},
            {"singles_week", t_advice_singles_week},
            {"singles_week_none", t_advice_singles_week_none},
            {"singles_twin_head", t_advice_singles_twin_head},
            {"singles_twin_tail", t_advice_singles_twin_tail},
            {"singles_google", t_advice_singles_google},
            {"singles_facebook", t_advice_singles_facebook},
            {"known_wrong_all_reproduce", t_advice_known_wrong_all_reproduce},
            {"rules_in_name_and_price", t_advice_rules_in_name_and_price},
            {"rule_sentence_names_edit", t_advice_rule_sentence_names_edit},
            {"renamed_post_advice_works", t_advice_renamed_post_advice_works},
            {"stale_post_edit_is_open", t_advice_stale_post_edit_is_open},
            {"stale_edit_refusal_caught", t_advice_stale_edit_refusal_caught})
