#include <stddef.h>
#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/explorebook/src/explorebook_part.h"

static bool begin_step(explorebook_step_ctx *ctx, const ev_view *view, const ev_head *head, ev_out *out) {
    const explorebook_book *book = explorebook_read_book(view);
    explorebook_scratch *scratch = explorebook_take_scratch(out, book);
    if (scratch == NULL) return false;
    *ctx = (explorebook_step_ctx){.view = view, .head = head, .scratch = scratch, .out = out};
    return true;
}

static void sync_rules_and_wake(const explorebook_step_ctx *ctx, uint32_t wake_s) {
    explorebook_sync_rules(ctx);
    clockwake_after_step(ctx->out, ev_view_kind(ctx->view, EXPLOREBOOK_BIND_CLOCK_WAKE),
                               explorebook_need(&ctx->scratch->after, ctx->head->time_us), wake_s);
}

void explorebook_on_target(const ev_view *view, const ev_head *head, const explore_target *event, ev_out *out) {
    explorebook_step_ctx ctx;
    if (!begin_step(&ctx, view, head, out)) return;
    uint32_t wake_s = ctx.scratch->after.wake_s;
    explorebook_book_on_target(&ctx.scratch->after, head, event, explorebook_view_tail(view));
    sync_rules_and_wake(&ctx, wake_s);
}

void explorebook_on_judged(const ev_view *view, const ev_head *head, const explore_judged *event, ev_out *out) {
    explorebook_step_ctx ctx;
    explorebook_refusal_args who = {.target = event->target};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_JUDGED;
    uint32_t wake_s = ctx.scratch->after.wake_s;
    uint8_t reason = explorebook_take_judged(&ctx.scratch->after, head, event, explorebook_view_tail(view));
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
    sync_rules_and_wake(&ctx, wake_s);
}

typedef struct find_answer {
    uint64_t version;
    explorebook_refusal_args who;
    uint32_t rule_idx;
    uint8_t reason;
} find_answer;

static void answer_find(const explorebook_step_ctx *ctx, const find_answer *answer) {
    if (answer->reason != 0) explorebook_refuse(ctx, answer->reason, &answer->who);
    explorebook_sync_rule(ctx, answer->rule_idx);
    if (answer->reason != 0) return;
    uint32_t cause_idx = explorebook_cause_index(&ctx->scratch->after, answer->who.cause);
    explorebook_try_case_seen(ctx, cause_idx, answer->version);
    explorebook_try_open_from_cause(ctx, cause_idx);
}

void explorebook_on_found(const ev_view *view, const ev_head *head, const explore_found *event, ev_out *out) {
    explorebook_step_ctx ctx;
    explorebook_rule_ref ref = {.rule_part = event->rule_part, .target = event->target,
                                .rule_number = event->rule_number, .rule_family = event->rule_family};
    find_answer answer = {.version = event->version, .who = {.cause = event->cause, .target = event->target}};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_FOUND;
    answer.reason = explorebook_take_found(&ctx.scratch->after, head, event, explorebook_view_tail(view));
    answer.rule_idx = explorebook_rule_index(&ctx.scratch->after, &ref);
    answer_find(&ctx, &answer);
}

void explorebook_on_found_again(const ev_view *view, const ev_head *head, const explore_found_again *event, ev_out *out) {
    explorebook_step_ctx ctx;
    find_answer answer = {.version = event->version, .who = {.cause = event->cause, .target = event->target}};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_FOUND_AGAIN;
    answer.reason = explorebook_take_found_again(&ctx.scratch->after, head, event);
    const explorebook_cause_row *cause = explorebook_find_cause(&ctx.scratch->after, event->cause);
    answer.rule_idx = cause != NULL ? cause->rule_index : EXPLOREBOOK_NO_INDEX;
    answer_find(&ctx, &answer);
}

void explorebook_on_checked(const ev_view *view, const ev_head *head, const explore_checked *event, ev_out *out) {
    explorebook_step_ctx ctx;
    explorebook_refusal_args who = {.cause = event->cause};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_CHECKED;
    const explorebook_book *after = &ctx.scratch->after;
    uint8_t reason = explorebook_take_checked(&ctx.scratch->after, head, event);
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
    uint32_t cause_idx = explorebook_cause_index(after, event->cause);
    if (cause_idx == EXPLOREBOOK_NO_INDEX || after->causes[cause_idx].checked_seq != head->seq) return;
    explorebook_try_open_from_cause(&ctx, cause_idx);
}

static void unpause_sim_on_close(const explorebook_book *book, const explore_case_closed *event, ev_out *out) {
    const explorebook_target_row *target = explorebook_find_target(book, event->target);
    if (target == NULL || target->sim_paused == 0 || target->sim_case != event->case_number) return;
    explore_paused pause = {.case_number = event->case_number, .target = event->target,
                            .cases = book->cases_since_limit, .limit = explorebook_effective_limit(book),
                            .is_on = 0, .why = EXPLORE_PAUSE_SIMULATION};
    explorebook_emit_paused(out, &pause);
}

void explorebook_on_case_closed(const ev_view *view, const ev_head *head, const explore_case_closed *event, ev_out *out) {
    explorebook_step_ctx ctx;
    explorebook_refusal_args who = {.cause = 0};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_CASE_CLOSED;
    uint8_t reason = explorebook_take_case_closed(&ctx.scratch->after, head, event);
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
    else unpause_sim_on_close(explorebook_read_book(view), event, out);
}

void explorebook_on_limit_set(const ev_view *view, const ev_head *head, const explore_limit_set *event, ev_out *out) {
    const explorebook_book *book = explorebook_read_book(view);
    explorebook_step_ctx ctx = {.head = head, .out = out, .what = EXPLOREBOOK_REFUSED_WHAT_LIMIT_SET};
    explorebook_refusal_args who = {.answer_to = event->answer_to, .person = event->person};
    explore_paused pause = {.said = head->seq, .person = event->person, .limit = event->limit,
                            .is_on = 0, .why = EXPLORE_PAUSE_LIMIT};
    uint8_t reason = explorebook_limit_refusal(event);
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
    else if (book != NULL && book->limit_paused != 0) explorebook_emit_paused(out, &pause);
}

void explorebook_on_rule_named(const ev_view *view, const ev_head *head, const explore_rule_named *event, ev_out *out) {
    explorebook_step_ctx ctx;
    explorebook_refusal_args who = {.target = event->target};
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_RULE_NAMED;
    uint8_t reason = explorebook_take_rule_named(&ctx.scratch->after, head, event);
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
}

static void refuse_said(const explorebook_step_ctx *ctx, const explore_rule_said *event, uint8_t reason) {
    explorebook_refusal_args who = {.answer_to = event->answer_to, .target = event->target, .person = event->person};
    explorebook_refuse(ctx, reason, &who);
}

static const explorebook_case_row *said_case(const explorebook_step_ctx *ctx, const explore_rule_said *event) {
    const explorebook_case_row *open = explorebook_find_open_case(&ctx->scratch->after, event->case_number);
    if (open == NULL) refuse_said(ctx, event, EXPLORE_REFUSED_CASE_NOT_OPEN);
    return open;
}

static void close_case(const explorebook_step_ctx *ctx, const explore_rule_said *event, const explorebook_case_row *open,
                       uint8_t how) {
    const explorebook_version_row *ver = explorebook_find_version(&ctx->scratch->after, open->version);
    uint8_t quiet = how == EXPLORE_HOW_RIGHT ? EXPLORE_QUIET_UNTIL_NEWER_APP : EXPLORE_QUIET_UNTIL_A_PERSON;
    explore_case_closed closed = {.case_number = open->case_number, .version = open->version, .cause = open->cause,
                                  .app_first = ver != NULL ? ver->app_first : 0,
                                  .screens_first = ver != NULL ? ver->screens_first : 0,
                                  .said = ctx->head->seq, .target = open->target, .project = open->project,
                                  .person = event->person, .how = how, .quiet = quiet};
    explorebook_emit_case_closed(ctx->out, &closed);
}

static void say_right(const explorebook_step_ctx *ctx, const explore_rule_said *event) {
    const explorebook_case_row *open = said_case(ctx, event);
    if (open != NULL) close_case(ctx, event, open, EXPLORE_HOW_RIGHT);
}

static void emit_said_rule(const explorebook_step_ctx *ctx, const explorebook_rule_row *rule,
                           const explore_rule_said *event, uint8_t wanted) {
    explore_rule_changed changed = {.rule_part = rule->rule_part, .counted = rule->good_judged,
                                    .said = ctx->head->seq, .target = rule->target, .person = event->person,
                                    .rule_number = rule->rule_number, .rule_family = rule->rule_family,
                                    .state = wanted, .state_before = rule->state, .why = EXPLORE_CHANGE_PERSON};
    explorebook_emit_rule_changed(ctx->out, &changed);
}

static uint8_t said_refusal(const explorebook_step_ctx *ctx, const explore_rule_said *event, bool closes,
                            uint32_t rule_idx) {
    const explorebook_case_row *open = explorebook_find_open_case(&ctx->scratch->after, event->case_number);
    if ((closes || event->say == EXPLORE_SAY_LIVE) && !explorebook_is_person(event->caller)) {
        return EXPLORE_REFUSED_ONLY_A_PERSON;
    }
    if (rule_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_RULES_FULL;
    return closes && open != NULL && open->rule_index != rule_idx ? EXPLORE_REFUSED_CONTRADICTS : 0;
}

static void apply_say_rule(const explorebook_step_ctx *ctx, const explore_rule_said *event, uint8_t wanted) {
    explorebook_rule_ref ref = {.rule_part = event->rule_part, .target = event->target,
                                .rule_number = event->rule_number, .rule_family = event->rule_family};
    bool closes = wanted == EXPLORE_STATE_OFF && event->case_number != 0;
    uint32_t rule_idx = explorebook_alloc_rule(&ctx->scratch->after, &ref);
    uint8_t reason = said_refusal(ctx, event, closes, rule_idx);
    if (reason != 0) {
        refuse_said(ctx, event, reason);
        return;
    }
    if (closes) {
        const explorebook_case_row *open = said_case(ctx, event);
        if (open == NULL) return;
        close_case(ctx, event, open, EXPLORE_HOW_RULE_WRONG);
    }
    const explorebook_rule_row *rule = &ctx->scratch->after.rules[rule_idx];
    if (rule->state != wanted) emit_said_rule(ctx, rule, event, wanted);
    else if (!closes) refuse_said(ctx, event, EXPLORE_REFUSED_IS_SO_ALREADY);
}

void explorebook_on_rule_said(const ev_view *view, const ev_head *head, const explore_rule_said *event, ev_out *out) {
    explorebook_step_ctx ctx;
    if (!begin_step(&ctx, view, head, out)) return;
    ctx.what = EXPLOREBOOK_REFUSED_WHAT_RULE_SAID;
    if (!explore_rule_said_sound(event)) refuse_said(&ctx, event, EXPLORE_REFUSED_CONTRADICTS);
    else if (event->say == EXPLORE_SAY_LIVE) apply_say_rule(&ctx, event, EXPLORE_STATE_LIVE);
    else if (event->say == EXPLORE_SAY_OFF) apply_say_rule(&ctx, event, EXPLORE_STATE_OFF);
    else if (event->say == EXPLORE_SAY_TRIAL) apply_say_rule(&ctx, event, EXPLORE_STATE_TRIAL);
    else if (!explorebook_is_person(event->caller)) refuse_said(&ctx, event, EXPLORE_REFUSED_ONLY_A_PERSON);
    else say_right(&ctx, event);
}

static uint8_t switched_refusal(const explorebook_book *book, const explore_switched *event) {
    bool all_off = explorebook_is_all_off(book);
    if (event->is_on != 0 && !explorebook_is_person(event->caller)) return EXPLORE_REFUSED_ONLY_A_PERSON;
    if (event->target == 0) return (event->is_on == 0) == all_off ? EXPLORE_REFUSED_IS_SO_ALREADY : 0;
    const explorebook_target_row *target = explorebook_find_target(book, event->target);
    if (event->is_on != 0 && all_off) return EXPLORE_REFUSED_ALL_OFF;
    if ((event->is_on == 0) == (target != NULL && target->person_paused != 0)) return EXPLORE_REFUSED_IS_SO_ALREADY;
    return explorebook_target_slot(book, event->target) == EXPLOREBOOK_NO_INDEX ? EXPLORE_REFUSED_VERSIONS_FULL : 0;
}

void explorebook_on_switched(const ev_view *view, const ev_head *head, const explore_switched *event, ev_out *out) {
    const explorebook_book *book = explorebook_read_book(view);
    if (book == NULL) return;
    explorebook_step_ctx ctx = {.head = head, .out = out, .what = EXPLOREBOOK_REFUSED_WHAT_SWITCHED};
    explorebook_refusal_args who = {.answer_to = event->answer_to, .target = event->target, .person = event->person};
    explore_paused pause = {.said = head->seq, .target = event->target, .person = event->person,
                            .cases = book->cases_since_limit, .limit = explorebook_effective_limit(book),
                            .is_on = event->is_on == 0 ? 1 : 0, .why = EXPLORE_PAUSE_PERSON};
    uint8_t reason = switched_refusal(book, event);
    if (reason != 0) explorebook_refuse(&ctx, reason, &who);
    else explorebook_emit_paused(out, &pause);
}

void explorebook_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    explorebook_step_ctx ctx;
    if (!begin_step(&ctx, view, head, out)) return;
    explorebook_book_on_clock_tick(&ctx.scratch->after, head, event);
    explorebook_sync_rules(&ctx);
    clockwake_after_tick(out, ev_view_kind(view, EXPLOREBOOK_BIND_CLOCK_WAKE),
                               explorebook_need(&ctx.scratch->after, head->time_us), event);
}

void explorebook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    explorebook_step_ctx ctx;
    if (!begin_step(&ctx, view, head, out)) return;
    explorebook_book_on_started(&ctx.scratch->after, head, event);
    clockwake_after_start(out, ev_view_kind(view, EXPLOREBOOK_BIND_CLOCK_WAKE),
                                explorebook_need(&ctx.scratch->after, head->time_us));
}

static clockwake_need explorebook_need_view(const ev_view *view, int64_t time_us) {
    return explorebook_need(explorebook_read_book(view), time_us);
}

const clockwake_probe explorebook_clock_probe = {
    .selector = "explore.explorebook",
    .wake_offset = offsetof(explorebook_book, wake_s),
    .need = explorebook_need_view,
};
