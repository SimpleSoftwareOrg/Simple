#include "lib/sim/itemsim/src/itemsim_internal.h"

#include <string.h>

itemsim_error itemsim_check_table(const stagetable *table) {
    stagetable_finding finding;
    if (table == 0) return ITEMSIM_E_TABLE_UNSOUND;
    finding = stagetable_sound(table);
    return finding.fault == STAGETABLE_SOUND ? ITEMSIM_OK : ITEMSIM_E_TABLE_UNSOUND;
}

itemsim_error itemsim_check_approval_page(uint32_t examples_count, uint32_t results_count) {
    return results_count < examples_count ? ITEMSIM_E_APPROVAL_MISSING_EX : ITEMSIM_OK;
}

itemsim_error itemsim_check_item_screen(const itemsim_item_meta *meta, uint32_t now_minute) {
    if (!meta->has_screen || meta->mockups_looked) return ITEMSIM_OK;
    if (!meta->mockups_asked) return ITEMSIM_E_EARLY_SCREEN;
    return itemsim_check_screen_start(meta->has_screen, meta->mockups_looked, meta->mockups_asked_minute, now_minute);
}

itemsim_error itemsim_check_screen_start(bool has_screen, bool looked, uint32_t asked_minute, uint32_t now_minute) {
    if (!has_screen || looked) return ITEMSIM_OK;
    if (now_minute >= asked_minute && now_minute - asked_minute >= ITEMSIM_DAY_MINUTES) return ITEMSIM_OK;
    return ITEMSIM_E_EARLY_SCREEN;
}

itemsim_error itemsim_check_program_report(bool has_report, stagetable_answer answer) {
    if (!has_report && answer == STAGETABLE_DONE) return ITEMSIM_E_NO_REPORT;
    if (answer == STAGETABLE_NO_CHANGE) return ITEMSIM_E_NO_REPORT;
    return ITEMSIM_OK;
}

itemsim_error itemsim_check_rule_gate(uint32_t rules_count, uint32_t checked_count, uint32_t reasoned_count) {
    if (checked_count > rules_count || reasoned_count > rules_count - checked_count) return ITEMSIM_E_RULE_UNCHECKED;
    return checked_count + reasoned_count < rules_count ? ITEMSIM_E_RULE_UNCHECKED : ITEMSIM_OK;
}

static bool is_protected_approval(askbook_kind kind) {
    return kind == ASKBOOK_APPROVE || kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_MONEY;
}

bool itemsim_approval_waits(askbook_kind kind, uint32_t elapsed_minutes) {
    (void)elapsed_minutes;
    if (is_protected_approval(kind)) return true;
    if (kind == ASKBOOK_VERSION_FOR_ALL || kind == ASKBOOK_DELETE_FOR_GOOD) return true;
    return kind == ASKBOOK_KEY_RIGHT_MACHINE || kind == ASKBOOK_PUBLIC_TEXT;
}

bool itemsim_is_shown(const itemsim_item_meta *meta) {
    return meta->live_others || meta->stage == STAGETABLE_APPROVAL || meta->stage == STAGETABLE_TO_MORE_PEOPLE;
}

itemsim_error itemsim_check_examples(const itemsim_item_meta *meta) {
    if (meta->examples_ask != 0 && !meta->examples_confirmed && !meta->examples_silent) return ITEMSIM_E_APPROVAL_MISSING_EX;
    return itemsim_check_approval_page(meta->examples_count, meta->example_results);
}

static itemsim_error check_meta_row(const itemsim_state *state, const itemsim_item_meta *meta) {
    const stagetable *table = stagetable_of(meta->table_kind);
    if (!meta->present) return ITEMSIM_OK;
    if (itemsim_is_shown(meta) && meta->example_results < meta->examples_count) return ITEMSIM_E_APPROVAL_MISSING_EX;
    if (meta->live_others && !itemsim_may_reach_others(state, meta)) return ITEMSIM_E_UNAPPROVED;
    if (meta->open && (table == 0 || stagetable_row_of(table, meta->stage) == 0)) return ITEMSIM_E_WAITS_FOR_NOTHING;
    return ITEMSIM_OK;
}

itemsim_error itemsim_check_closed(const itemsim_state *before, const itemsim_state *after) {
    for (uint32_t index = 0; index < before->meta_count; index++) {
        const itemsim_item_meta *row = &before->meta[index];
        if (!row->open && memcmp(row, &after->meta[index], sizeof *row) != 0) return ITEMSIM_E_CLOSED_CHANGED;
    }
    return ITEMSIM_OK;
}

static itemsim_error check_active_steps(const itemsim_state *state) {
    for (uint32_t first = 0; first < ITEMSIM_ACTIVE_MOST; first++) {
        const itemsim_step_slot *left = &state->steps[first];
        if (!left->active) continue;
        for (uint32_t second = first + 1u; second < ITEMSIM_ACTIVE_MOST; second++) {
            const itemsim_step_slot *right = &state->steps[second];
            if (!right->active) continue;
            if (left->item == right->item && left->role == right->role && left->place == right->place) {
                return ITEMSIM_E_DOUBLE_STEP;
            }
        }
    }
    return ITEMSIM_OK;
}

static itemsim_error check_one_ask(const askbook_ask *entry) {
    askbook_how how = entry->settled.how;
    bool restricted = itemsim_approval_waits(entry->question.kind, 0) || entry->question.undo == ASKBOOK_LASTS;
    if (how == ASKBOOK_STANDS_OPEN && entry->question.kind == ASKBOOK_NO_KIND) return ITEMSIM_E_WAITS_FOR_NOTHING;
    if (!restricted) return ITEMSIM_OK;
    if (how == ASKBOOK_BY_SILENCE || how == ASKBOOK_BY_AGENT || how == ASKBOOK_BY_LIMIT) return ITEMSIM_E_SILENT_PUBLIC;
    if (how == ASKBOOK_BY_STANDING_YES) return ITEMSIM_E_UNAPPROVED;
    return ITEMSIM_OK;
}

static itemsim_error check_open_asks(const itemsim_state *state) {
    for (uint32_t index = 0; index < state->asks.count; index++) {
        itemsim_error err = check_one_ask(&state->asks.asks[index]);
        if (err != ITEMSIM_OK) return err;
    }
    return ITEMSIM_OK;
}

itemsim_error itemsim_check_invariants(const itemsim_state *state) {
    itemsim_error err = check_active_steps(state);
    if (err == ITEMSIM_OK) err = check_open_asks(state);
    if (err != ITEMSIM_OK) return err;
    for (uint32_t index = 0; index < state->meta_count; index++) {
        err = check_meta_row(state, &state->meta[index]);
        if (err != ITEMSIM_OK) return err;
    }
    return ITEMSIM_OK;
}

uint32_t itemsim_rule_coverage(const itemsim_case *cases, size_t count, itemsim_rule_status *out) {
    uint32_t covered = 0;
    for (uint32_t rule = 1; rule <= ITEMSIM_RULES; rule++) {
        uint32_t bit = itemsim_rule_bit(rule);
        uint32_t hits = 0;
        for (size_t index = 0; index < count; index++) {
            if ((cases[index].rules_mask & bit) != 0) hits++;
        }
        out[rule - 1u].rule = rule;
        out[rule - 1u].case_count = hits;
        out[rule - 1u].checked = hits > 0;
        out[rule - 1u].label = hits > 0 ? "checked" : "not checked";
        if (hits > 0) covered++;
    }
    return covered;
}
