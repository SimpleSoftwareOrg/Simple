#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_ARGS_CAP = 256,
    ADVICE_OUTCOME_AUTO = 0,
    ADVICE_OUTCOME_ONLINE = 1,
    ADVICE_SCHEDULE_TURNS = 4
};

typedef struct advice_tool_map {
    uint16_t tool;
    uint8_t step;
    uint8_t reserved[5];
} advice_tool_map;

static const advice_tool_map ADVICE_TOOLS[] = {
    {.tool = POSTING_TOOL_SHOW, .step = ADVICE_STEP_SHOW},
    {.tool = POSTING_TOOL_WAITING, .step = ADVICE_STEP_WAITING},
    {.tool = POSTING_TOOL_ALERTS, .step = ADVICE_STEP_ALERTS},
    {.tool = POSTING_TOOL_WAITING_ALL, .step = ADVICE_STEP_WAITING_ALL},
    {.tool = POSTING_TOOL_WHERE, .step = ADVICE_STEP_WHERE},
    {.tool = POSTING_TOOL_SCHEDULE, .step = ADVICE_STEP_SCHEDULE},
    {.tool = POSTING_TOOL_WITHDRAW, .step = ADVICE_STEP_WITHDRAW},
    {.tool = POSTING_TOOL_EDIT, .step = ADVICE_STEP_EDIT},
    {.tool = POSTING_TOOL_APPROVE, .step = ADVICE_STEP_APPROVE},
    {.tool = POSTING_TOOL_REJECT, .step = ADVICE_STEP_REJECT},
    {.tool = POSTING_TOOL_RESOLVE, .step = ADVICE_STEP_RESOLVE}
};

static advice_way advice_way_pool[ADVICE_MAX_WAYS];
static advice_way advice_curr_way;
static char advice_line_buf[ADVICE_MAX_SENTENCE];
static char advice_reply_snap[WALK_REPLY];
static char advice_reads_buf[5][WALK_REPLY];
static char advice_args_buf[ADVICE_ARGS_CAP];
static char advice_note_buf[ADVICE_MAX_NOTE];
static char advice_pub_buf[WALK_HEX];
static walk_step advice_walk_step;
static advice_context advice_hist_ctx;
static uint8_t advice_reads_reason[5];

uint8_t advice_last_reason(void) {
    advice_case_mark();
    const posting_bench_record *record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_POSTING_ANSWERED);
    editorial_posting_answered answer;
    if (record == NULL || record->head.len < sizeof answer) {
        return 0u;
    }
    memcpy(&answer, record->payload, sizeof answer);
    return answer.reason;
}

static bool advice_setup_name_term(ctest_t *test, unsigned char *room) {
    editorial_rule_term term = {.term_bytes = 6u};
    approval_kit_name(test, "Winter banned");
    memcpy(room, &term, sizeof term);
    memcpy(room + sizeof term, "banned", 6u);
    return posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED,
                              room, posting_kit_u32(sizeof term + 6u)) == EVSTEP_DONE;
}

static bool advice_apply_setup(ctest_t *test, uint8_t setup) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    if (setup == ADVICE_SETUP_NAME_TERM) {
        return advice_setup_name_term(test, room);
    }
    if (setup == ADVICE_SETUP_NAME_PRICE) {
        editorial_rule_cadence_set cadence = {
            .channel = walk_now()->channel, .max_per_day = 2u, .forbid_prices = 1u
        };
        approval_kit_name(test, "Winter 10 EUR");
        return posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET,
                                  &cadence, sizeof cadence) == EVSTEP_DONE;
    }
    return setup != ADVICE_SETUP_TEXT_PRICE || (walk_act(test, 'J') && walk_act(test, 'F'));
}

bool advice_replay(ctest_t *test, const advice_context *context) {
    advice_case_mark();
    if (!walk_play(test, context->history)) {
        return false;
    }
    if (context->setup != ADVICE_SETUP_PLAIN && !advice_apply_setup(test, context->setup)) {
        return false;
    }
    if (context->delay_s > 0u) {
        walk_pass(context->delay_s);
    }
    return true;
}

static bool advice_do_compose(ctest_t *test, advice_context *context) {
    const char *text = walk_now()->text_max > 0u && walk_now()->text_max <= 8u ? "Hi" : "Composed";
    context->compose_seq += 1u;
    (void)snprintf(advice_args_buf, sizeof advice_args_buf,
                   "{\"key\":\"adv-%u\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"}",
                   (unsigned)context->compose_seq, (unsigned)walk_now()->channel,
                   (long long)walk_now()->start_utc, text);
    return approval_kit_tool(test, ADVICE_COMPOSE_TOOL, advice_args_buf);
}

static char advice_do_buf[ADVICE_MAX_SENTENCE];

static void advice_pick_pub(const advice_step *step) {
    const walk_call *lost = walk_open_loss(NULL);
    if (step->pub_id[0] != '\0') {
        (void)snprintf(advice_pub_buf, WALK_HEX, "%s", step->pub_id);
    } else if (lost != NULL && lost->pub_id[0] != '\0') {
        (void)snprintf(advice_pub_buf, WALK_HEX, "%s", lost->pub_id);
    } else {
        (void)snprintf(advice_pub_buf, WALK_HEX, "%s", walk_now()->started);
    }
}

static bool advice_do_resolve(ctest_t *test, const advice_step *step) {
    const char *outcome = step->outcome == ADVICE_OUTCOME_ONLINE ? "online" : "not_online";
    advice_pick_pub(step);
    if (advice_pub_buf[0] == '\0') {
        return false;
    }
    if (step->outcome == ADVICE_OUTCOME_AUTO) {
        const walk_call *match = walk_open_loss(advice_pub_buf);
        outcome = (match != NULL ? match->was_done != 0u : walk_online() > 0u) ? "online" : "not_online";
    }
    (void)snprintf(advice_args_buf, sizeof advice_args_buf,
                   "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", advice_pub_buf, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, advice_args_buf);
}

static bool advice_try_suggested_at(ctest_t *test, const char *suggested) {
    (void)snprintf(advice_args_buf, sizeof advice_args_buf,
                   ",\"at\":\"%.16s\"", suggested + strlen("call schedule with at \""));
    return walk_post_tool(test, POSTING_TOOL_SCHEDULE, advice_args_buf);
}

static bool advice_do_schedule(ctest_t *test) {
    for (uint32_t turn = 0u; turn < ADVICE_SCHEDULE_TURNS; turn++) {
        const char *suggested;
        if (walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"")) {
            return true;
        }
        suggested = strstr(approval_kit_reply(), "call schedule with at \"");
        if (suggested != NULL) {
            return advice_try_suggested_at(test, suggested);
        }
        if (!approval_kit_says("wait until it is deleted")) {
            return false;
        }
        walk_settle(test);
        if (walk_online() > 0u) {
            walk_try_first(test);
        }
    }
    return false;
}

static bool advice_do_withdraw(ctest_t *test) {
    bool is_taken = walk_act(test, 'w');
    if (is_taken && walk_online() > 0u) {
        walk_settle(test);
    }
    return is_taken;
}

static bool advice_do_where(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char hex[WALK_HEX];
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    walk_hex(event_id, hex);
    (void)snprintf(advice_args_buf, sizeof advice_args_buf, "{\"event_id\":\"%s\"}", hex);
    return approval_kit_tool(test, POSTING_TOOL_WHERE, advice_args_buf);
}

static bool advice_do_read(ctest_t *test, uint8_t kind) {
    if (kind == ADVICE_STEP_SHOW) {
        return walk_post_tool(test, POSTING_TOOL_SHOW, "");
    }
    if (kind == ADVICE_STEP_WAITING) {
        return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}");
    }
    if (kind == ADVICE_STEP_ALERTS) {
        return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}");
    }
    if (kind == ADVICE_STEP_WAITING_ALL) {
        return approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}");
    }
    return kind == ADVICE_STEP_WHERE && advice_do_where(test);
}

static bool advice_is_mutating(uint8_t kind) {
    return kind >= ADVICE_STEP_EDIT && kind <= ADVICE_STEP_ROUTE_IDS;
}

static bool advice_run_hand(uint8_t kind) {
    if (kind == ADVICE_STEP_HAND_DELETE) {
        walk_delete_by_hand(walk_own_number());
        return true;
    }
    if (kind == ADVICE_STEP_HAND_CORRECT) {
        walk_correct_by_hand();
        return true;
    }
    walk_post_by_hand();
    return true;
}

static bool advice_run_hand_or_manual(ctest_t *test, const advice_step *step) {
    if (step->kind == ADVICE_STEP_HAND_DELETE || step->kind == ADVICE_STEP_HAND_CORRECT ||
        step->kind == ADVICE_STEP_HAND_POST) {
        return advice_run_hand(step->kind);
    }
    if (step->kind != ADVICE_STEP_MANUAL_POSTED && step->kind != ADVICE_STEP_MANUAL_SKIP) {
        return advice_do_read(test, step->kind);
    }
    memset(&advice_walk_step, 0, sizeof advice_walk_step);
    (void)snprintf(advice_walk_step.name, sizeof advice_walk_step.name, "%s", advice_step_name(step->kind));
    (void)snprintf(advice_walk_step.pub_id, sizeof advice_walk_step.pub_id, "%s", step->pub_id);
    return walk_take(test, &advice_walk_step);
}

static bool advice_run_other(ctest_t *test, const advice_step *step) {
    if (step->kind == ADVICE_STEP_PUBLISH) {
        return walk_act(test, 'P');
    }
    if (step->kind == ADVICE_STEP_WAIT) {
        walk_pass(ADVICE_WAIT_SECONDS);
        return true;
    }
    if (step->kind == ADVICE_STEP_RESOLVE) {
        return advice_do_resolve(test, step);
    }
    return advice_run_hand_or_manual(test, step);
}

static bool advice_do_route_ids(ctest_t *test) {
    if (walk_now()->place == WALK_PLACE_OTHER && !walk_act(test, 'd')) {
        return false;
    }
    return walk_act(test, 'U');
}

static bool advice_exec_step(ctest_t *test, advice_context *context, const advice_step *step) {
    advice_case_mark();
    static const char LETTERS[] = "earwp";
    advice_bump_calls();
    if (step->kind == ADVICE_STEP_WITHDRAW) {
        return advice_do_withdraw(test);
    }
    if (step->kind == ADVICE_STEP_SCHEDULE) {
        return advice_do_schedule(test);
    }
    if (step->kind >= ADVICE_STEP_EDIT && step->kind <= ADVICE_STEP_REJECT) {
        return walk_act(test, LETTERS[step->kind - ADVICE_STEP_EDIT]);
    }
    if (step->kind == ADVICE_STEP_ROUTE_IDS) {
        return advice_do_route_ids(test);
    }
    return step->kind == ADVICE_STEP_COMPOSE ? advice_do_compose(test, context) : advice_run_other(test, step);
}

static void advice_exec_step_into(ctest_t *test, advice_context *context, const advice_step *step, bool *accepted) {
    bool ok = advice_exec_step(test, context, step);
    if (accepted != NULL) *accepted = ok;
}

bool advice_run_step(ctest_t *test, advice_context *context, const advice_step *step) {
    bool accepted = false;
    advice_exec_step_into(test, context, step, &accepted);
    return accepted;
}

void advice_probe_step(ctest_t *test, advice_context *context, const advice_step *step) {
    advice_exec_step_into(test, context, step, NULL);
}

static bool advice_skip_conditional(const advice_way *way, const advice_step *step) {
    return step->kind == ADVICE_STEP_WITHDRAW &&
           strstr(way->text, "If a post is still live") != NULL && walk_online() == 0u;
}

static bool advice_step_updates_reply(uint8_t kind) {
    return advice_is_mutating(kind) && kind != ADVICE_STEP_ROUTE_IDS &&
           kind != ADVICE_STEP_PUBLISH && kind != ADVICE_STEP_WAIT;
}

static bool advice_report_step(ctest_t *test, advice_context *context,
                               const advice_way *way, const advice_step *step) {
    bool accepted = advice_run_step(test, context, step);
    context->reason = advice_last_reason();
    context->step = step->kind;
    if (!accepted) {
        (void)snprintf(advice_note_buf, sizeof advice_note_buf, "%s refused (%.90s) from %.90s",
                       advice_step_name(step->kind), approval_kit_reply(), way->text);
        advice_emit_finding(test, context, ADVICE_FIND_REFUSED, advice_note_buf);
        return false;
    }
    if (advice_step_updates_reply(step->kind) && approval_kit_says(way->text)) {
        (void)snprintf(advice_note_buf, sizeof advice_note_buf, "same advice after %s: %.150s",
                       advice_step_name(step->kind), way->text);
        advice_emit_finding(test, context, ADVICE_FIND_SAME_ADVICE, advice_note_buf);
        return false;
    }
    return true;
}

static bool advice_follow_steps(ctest_t *test, advice_context *context, const advice_way *way) {
    for (uint32_t index = 0u; index < way->count; index++) {
        const advice_step *step = &way->steps[index];
        if (!advice_skip_conditional(way, step) && !advice_report_step(test, context, way, step)) {
            return false;
        }
    }
    return true;
}

void advice_run_followed_way(ctest_t *test, advice_context *context, const advice_way *way) {
    advice_case_mark();
    if (advice_follow_steps(test, context, way)) {
        advice_check_end(test, context, way);
    }
}

static void advice_follow_one(ctest_t *test, advice_context *context, const advice_way *way) {
    if (way->unplayable != 0u) {
        advice_bump_unplayable();
        return;
    }
    if (!advice_replay(test, context)) {
        return;
    }
    advice_bump_ways();
    advice_run_followed_way(test, context, way);
}

static const char *advice_trim_do_tail(const char *start) {
    static const char *const ENDS[] = {
        " channel=", " channel_name=", " date=", " proposed=", " post_id=",
        " title=", " severity=", " as_things_stand", " written=", " online=", " hash="
    };
    size_t len = strlen(start);
    for (size_t index = 0u; index < sizeof ENDS / sizeof ENDS[0]; index++) {
        const char *hit = strstr(start, ENDS[index]);
        if (hit != NULL && (size_t)(hit - start) < len) {
            len = (size_t)(hit - start);
        }
    }
    if (len >= ADVICE_MAX_SENTENCE) {
        len = ADVICE_MAX_SENTENCE - 1u;
    }
    memcpy(advice_do_buf, start, len);
    advice_do_buf[len] = '\0';
    return advice_do_buf;
}

static void advice_follow_ways(ctest_t *test, advice_context *context,
                               const char *line, size_t way_count) {
    for (size_t index = 0u; index < way_count; index++) {
        if (!advice_parse_way(advice_way_pool[index].text, line, &advice_curr_way)) {
            context->step = ADVICE_STEP_NONE;
            context->reason = advice_last_reason();
            advice_emit_finding(test, context, ADVICE_FIND_UNHANDLED, advice_way_pool[index].text);
            continue;
        }
        advice_follow_one(test, context, &advice_curr_way);
    }
}

static void advice_check_line(ctest_t *test, advice_context *context, const char *line) {
    const char *marker;
    size_t way_count = 0u;
    if (advice_line_should_skip(line)) {
        return;
    }
    marker = strstr(line, " do=");
    marker = marker != NULL ? advice_trim_do_tail(marker + 4) : line;
    if (!advice_leads_match(marker)) {
        context->step = ADVICE_STEP_NONE;
        context->reason = advice_last_reason();
        advice_emit_finding(test, context, ADVICE_FIND_UNKNOWN_LEAD, marker);
        return;
    }
    if (advice_split_ways(marker, advice_way_pool, &way_count)) advice_follow_ways(test, context, line, way_count);
}

static void advice_check_quiet_line(ctest_t *test, advice_context *context, const char *line) {
    if (strstr(line, "is a quiet day") == NULL) {
        return;
    }
    if (advice_quiet_claim_right(line)) {
        return;
    }
    (void)snprintf(advice_note_buf, sizeof advice_note_buf, "quiet day without every day quiet: %.150s", line);
    advice_emit_finding(test, context, ADVICE_FIND_QUIET_CLAIM, advice_note_buf);
}

static bool advice_says_all_is_done(const char *line) {
    return strstr(line, "The event is over, nothing to do.") != NULL || strstr(line, "The event has begun, so nothing can go out for it any more.") != NULL;
}

static void advice_check_online_line(ctest_t *test, advice_context *context, const char *line) {
    if (!advice_says_all_is_done(line) || (walk_online() == 0u && walk_open_loss(NULL) == NULL)) {
        return;
    }
    (void)snprintf(advice_note_buf, sizeof advice_note_buf, "nothing to do, and a message may be online: %.150s", line);
    advice_emit_finding(test, context, ADVICE_FIND_ONLINE_CLAIM, advice_note_buf);
}

void advice_check_claims(ctest_t *test, advice_context *context, const char *line) {
    advice_check_quiet_line(test, context, line);
    advice_check_online_line(test, context, line);
}

void advice_check_reply(ctest_t *test, advice_context *context, const char *reply) {
    advice_case_mark();
    const char *cursor = reply;
    while (*cursor != '\0') {
        size_t len = strcspn(cursor, "\n");
        size_t copy = len < ADVICE_MAX_SENTENCE - 1u ? len : ADVICE_MAX_SENTENCE - 1u;
        memcpy(advice_line_buf, cursor, copy);
        advice_line_buf[copy] = '\0';
        cursor += len + (cursor[len] == '\n' ? 1u : 0u);
        advice_check_claims(test, context, advice_line_buf);
        advice_check_line(test, context, advice_line_buf);
    }
}

static bool advice_probe_check(ctest_t *test, advice_context *context, size_t index) {
    advice_step probe = {.outcome = ADVICE_OUTCOME_AUTO};
    uint32_t used_before;
    bool accepted;
    context->tool = ADVICE_TOOLS[index].tool;
    probe.kind = ADVICE_TOOLS[index].step;
    if (!advice_replay(test, context)) {
        return false;
    }
    used_before = approval_kit_bench()->area.used;
    accepted = advice_run_step(test, context, &probe);
    if ((context->tool == POSTING_TOOL_RESOLVE && accepted) || approval_kit_bench()->area.used == used_before) {
        return true;
    }
    context->reason = advice_last_reason();
    context->step = ADVICE_STEP_NONE;
    (void)snprintf(advice_reply_snap, sizeof advice_reply_snap, "%s", approval_kit_reply());
    advice_check_reply(test, context, advice_reply_snap);
    return true;
}

static void advice_check_tool_range(ctest_t *test, advice_context *context, size_t start, size_t end) {
    for (size_t index = start; index < end; index++) {
        if (!advice_probe_check(test, context, index)) {
            return;
        }
    }
}

static void advice_gather_reads(ctest_t *test, advice_context *context, size_t read_count) {
    advice_step probe = {.outcome = ADVICE_OUTCOME_AUTO};
    for (size_t index = 0u; index < read_count; index++) {
        probe.kind = ADVICE_TOOLS[index].step;
        advice_probe_step(test, context, &probe);
        advice_reads_reason[index] = advice_last_reason();
        (void)snprintf(advice_reads_buf[index], WALK_REPLY, "%s", approval_kit_reply());
    }
    for (size_t index = 0u; index < read_count; index++) {
        context->tool = ADVICE_TOOLS[index].tool;
        context->step = ADVICE_STEP_NONE;
        context->reason = advice_reads_reason[index];
        advice_check_reply(test, context, advice_reads_buf[index]);
    }
}

static void advice_init_ctx(const char *history, uint32_t delay_s, uint8_t setup) {
    memset(&advice_hist_ctx, 0, sizeof advice_hist_ctx);
    (void)snprintf(advice_hist_ctx.history, sizeof advice_hist_ctx.history, "%s", history);
    advice_hist_ctx.delay_s = delay_s;
    advice_hist_ctx.setup = setup;
}

void advice_check_history(ctest_t *test, const char *history, uint32_t delay_s, uint8_t setup) {
    advice_case_mark();
    size_t total = sizeof ADVICE_TOOLS / sizeof ADVICE_TOOLS[0];
    advice_init_ctx(history, delay_s, setup);
    if (!advice_replay(test, &advice_hist_ctx)) {
        return;
    }
    advice_bump_histories();
    advice_gather_reads(test, &advice_hist_ctx, 5u);
    advice_check_tool_range(test, &advice_hist_ctx, 5u, total);
}

void advice_check_core_history(ctest_t *test, const char *history, uint32_t delay_s) {
    advice_case_mark();
    advice_init_ctx(history, delay_s, ADVICE_SETUP_PLAIN);
    if (!advice_replay(test, &advice_hist_ctx)) {
        return;
    }
    advice_bump_histories();
    advice_gather_reads(test, &advice_hist_ctx, 3u);
    advice_check_tool_range(test, &advice_hist_ctx, 5u, 7u);
}
