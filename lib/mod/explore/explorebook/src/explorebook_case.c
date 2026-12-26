#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

static bool can_open_for_cause(const explorebook_book *book, const explorebook_cause_row *cause,
                               const explorebook_version_row *ver) {
    if (cause->has_open != 0 || cause->has_checked == 0) return false;
    if (cause->has_closed != 0 && !explorebook_version_newer_than_close(cause, ver->app_first, ver->screens_first)) {
        return false;
    }
    if (cause->rule_index >= EXPLOREBOOK_MAX_RULES) return false;
    return book->rules[cause->rule_index].state == EXPLORE_STATE_LIVE && explorebook_target_is_on(book, cause->target);
}

static uint32_t build_case_tail(unsigned char *tail, const explorebook_target_row *tgt,
                                const explorebook_cause_row *cause) {
    uint32_t offset = 0;
    if (tgt->name_bytes > 0) {
        memcpy(tail, tgt->name, tgt->name_bytes);
        offset += tgt->name_bytes;
    }
    if (cause->find_rule_bytes > 0) {
        memcpy(tail + offset, cause->find_rule, cause->find_rule_bytes);
        offset += cause->find_rule_bytes;
    }
    return offset;
}

static void fill_case_proof(explore_case_opened *opened, const explorebook_cause_row *cause,
                            const explorebook_rule_row *rule) {
    opened->find = cause->last_find_seq;
    opened->checked = cause->checked_seq;
    opened->cause = cause->cause;
    opened->before = cause->last_case;
    opened->rule_part = rule->rule_part;
    memcpy(opened->list_digest, cause->checked_digest, EXPLORE_DIGEST_BYTES);
    opened->list_bytes = cause->checked_bytes;
    opened->steps_before = cause->find_steps;
    opened->steps = cause->checked_steps;
    opened->rule_number = rule->rule_number;
    opened->rule_bytes = cause->find_rule_bytes;
    opened->rule_family = rule->rule_family;
    opened->way = cause->find_way;
    opened->about = cause->checked_came_back == cause->checked_runs ? EXPLORE_ABOUT_PRODUCT : EXPLORE_ABOUT_SIMULATION;
    opened->runs = cause->checked_runs;
    opened->came_back = cause->checked_came_back;
    opened->finished = cause->checked_finished;
}

static void fill_case_opened(explore_case_opened *opened, const explorebook_step_ctx *ctx, uint32_t cause_idx,
                             uint32_t place) {
    const explorebook_book *book = &ctx->scratch->after;
    const explorebook_cause_row *cause = &book->causes[cause_idx];
    const explorebook_version_row *ver = &book->versions[explorebook_version_index(book, cause->last_find_version)];
    const explorebook_target_row *tgt = &book->targets[explorebook_target_index(book, cause->target)];
    memset(opened, 0, sizeof *opened);
    fill_case_proof(opened, cause, &book->rules[cause->rule_index]);
    opened->version = ver->version;
    opened->good_version = ver->good_version;
    opened->found_us = cause->last_find_us > 0 ? cause->last_find_us : (ctx->head->time_us > 0 ? ctx->head->time_us : 1);
    opened->target = tgt->target;
    opened->project = tgt->project;
    opened->place = place;
    opened->limit = explorebook_effective_limit(book);
    opened->name_bytes = tgt->name_bytes;
}

void explorebook_try_open_from_cause(const explorebook_step_ctx *ctx, uint32_t cause_idx) {
    explorebook_book *book = &ctx->scratch->after;
    const explorebook_cause_row *cause = &book->causes[cause_idx];
    uint32_t ver_idx = explorebook_version_index(book, cause->last_find_version);
    uint32_t tgt_idx = explorebook_target_index(book, cause->target);
    if (ver_idx == EXPLOREBOOK_NO_INDEX || tgt_idx == EXPLOREBOOK_NO_INDEX) return;
    if (!can_open_for_cause(book, cause, &book->versions[ver_idx])) return;
    if (book->cases_since_limit >= explorebook_effective_limit(book)) return;
    if (explorebook_alloc_case(book) == EXPLOREBOOK_NO_INDEX) {
        explorebook_refusal_args args = {.cause = cause->cause, .target = cause->target};
        explorebook_refuse(ctx, EXPLORE_REFUSED_CASES_FULL, &args);
        return;
    }
    explore_case_opened opened;
    fill_case_opened(&opened, ctx, cause_idx, explorebook_sat_add_u32(book->cases_since_limit, 1));
    uint32_t tail_bytes = build_case_tail(ctx->scratch->tail, &book->targets[tgt_idx], cause);
    (void)explorebook_send_case_opened(ctx->out, &opened, ctx->scratch->tail, tail_bytes);
}

void explorebook_on_case_opened(const ev_view *view, const ev_head *head, const explore_case_opened *event, ev_out *out) {
    (void)view;
    explore_paused pause = {.case_number = head->seq, .target = event->target, .cases = event->place,
                            .limit = event->limit, .is_on = 1, .why = EXPLORE_PAUSE_SIMULATION};
    if (event->about == EXPLORE_ABOUT_SIMULATION) (void)explorebook_emit_paused(out, &pause);
    if (event->place < event->limit) return;
    pause = (explore_paused){.cases = event->place, .limit = event->limit, .is_on = 1, .why = EXPLORE_PAUSE_LIMIT};
    (void)explorebook_emit_paused(out, &pause);
}

static const explorebook_case_row *open_case_for_cause(const explorebook_book *book, uint64_t cause) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CASES; index++) {
        if (book->cases[index].used != 0 && book->cases[index].cause == cause) return &book->cases[index];
    }
    return NULL;
}

void explorebook_try_case_seen(const explorebook_step_ctx *ctx, uint32_t cause_idx, uint64_t version) {
    const explorebook_book *book = &ctx->scratch->after;
    const explorebook_cause_row *cause = &book->causes[cause_idx];
    const explorebook_case_row *open = open_case_for_cause(book, cause->cause);
    explore_case_seen event;
    uint32_t times = cause->count - cause->case_base;
    if (open == NULL || cause->has_open == 0 || explorebook_seen_tier_of(times) <= cause->seen_tier) return;
    memset(&event, 0, sizeof event);
    event.case_number = open->case_number;
    event.version = version;
    event.cause = cause->cause;
    event.target = open->target;
    event.project = open->project;
    event.times = times;
    (void)explorebook_emit_case_seen(ctx->out, &event);
}
