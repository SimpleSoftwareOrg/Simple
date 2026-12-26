#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

bool explorebook_version_newer_than_close(const explorebook_cause_row *cause, uint64_t app_first, uint64_t screens_first) {
    if (cause->quiet == EXPLORE_QUIET_UNTIL_A_PERSON || app_first == 0) return false;
    if (cause->quiet == EXPLORE_QUIET_UNTIL_NEWER_APP) return app_first > cause->close_app_first;
    if (app_first > cause->close_app_first) return true;
    return app_first == cause->close_app_first && screens_first > cause->close_screens_first;
}

static bool named_newer_app(const explorebook_rule_row *row, const explorebook_version_row *ver, uint64_t seq) {
    if (ver->app_first != row->named_app_first) return ver->app_first > row->named_app_first;
    if (ver->screens_first != row->named_screens_first) return ver->screens_first > row->named_screens_first;
    return seq > row->named_seq;
}

static bool named_newer_shared(const explorebook_rule_row *row, const explorebook_version_row *ver, uint64_t seq) {
    if (ver->has_screen != row->named_has_screen) return ver->has_screen > row->named_has_screen;
    if (ver->app_first != row->named_app_first) return ver->app_first > row->named_app_first;
    return seq > row->named_seq;
}

bool explorebook_named_is_newer(const explorebook_rule_row *row, const explorebook_version_row *ver, uint64_t seq) {
    if (row->named_seq == 0) return true;
    return row->rule_family == EXPLORE_FAMILY_APP ? named_newer_app(row, ver, seq) : named_newer_shared(row, ver, seq);
}

uint8_t explorebook_wanted_rule_state(const explorebook_rule_row *rule, uint8_t *why, uint64_t *find_seq) {
    *why = 0;
    *find_seq = 0;
    if (rule->used == 0 || rule->state != EXPLORE_STATE_TRIAL) return rule->state;
    if (rule->found_on_live != 0 && rule->found_on_live_find != 0) {
        *why = EXPLORE_CHANGE_FOUND;
        *find_seq = rule->found_on_live_find;
        return EXPLORE_STATE_WAITS;
    }
    if (rule->not_counted == 0 && rule->good_judged >= EXPLOREBOOK_RULE_LIVE_JUDGED) {
        *why = EXPLORE_CHANGE_ENOUGH;
        return EXPLORE_STATE_LIVE;
    }
    return rule->state;
}

bool explorebook_has_pending_rule(const explorebook_book *book) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_RULES; index++) {
        uint8_t why = 0;
        uint64_t find_seq = 0;
        const explorebook_rule_row *rule = &book->rules[index];
        if (rule->used != 0 && explorebook_wanted_rule_state(rule, &why, &find_seq) != rule->state) return true;
    }
    return false;
}

static bool sync_rule(const explorebook_step_ctx *ctx, explorebook_rule_row *rule) {
    explore_rule_changed event;
    memset(&event, 0, sizeof event);
    event.state = explorebook_wanted_rule_state(rule, &event.why, &event.find);
    if (rule->used == 0 || event.state == rule->state) return false;
    event.rule_part = rule->rule_part;
    event.counted = rule->good_judged;
    event.target = rule->target;
    event.rule_number = rule->rule_number;
    event.rule_family = rule->rule_family;
    event.state_before = rule->state;
    if (!explorebook_emit_rule_changed(ctx->out, &event)) return false;
    rule->state = event.state;
    return true;
}

void explorebook_sync_rule(const explorebook_step_ctx *ctx, uint32_t rule_idx) {
    if (rule_idx < EXPLOREBOOK_MAX_RULES) (void)sync_rule(ctx, &ctx->scratch->after.rules[rule_idx]);
}

void explorebook_sync_rules(const explorebook_step_ctx *ctx) {
    uint32_t sent = 0;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_RULES && sent < EXPLOREBOOK_PER_STEP; index++) {
        if (sync_rule(ctx, &ctx->scratch->after.rules[index])) sent++;
    }
}
