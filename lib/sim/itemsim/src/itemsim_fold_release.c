#include "lib/sim/itemsim/src/itemsim_internal.h"

static itemsim_error check_paper_checked(const itemsim_state *state, const itemsim_item_meta *meta, const itemsim_fact *fact) {
    itemsim_error err = ITEMSIM_OK;
    uint32_t next_examples = fact->place > meta->examples_count ? fact->place : meta->examples_count;
    if (state->strict_program_report) err = itemsim_check_program_report(fact->flag_first, fact->stage_answer);
    if (err == ITEMSIM_OK && fact->value > 0) err = itemsim_check_rule_gate(fact->value, fact->extra, fact->tokens);
    if (err != ITEMSIM_OK) return err;
    if (itemsim_is_shown(meta)) return itemsim_check_approval_page(next_examples, fact->role);
    return ITEMSIM_OK;
}

static itemsim_error fold_paper_checked(const itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    itemsim_error err = check_paper_checked(state, meta, fact);
    if (err != ITEMSIM_OK) return err;
    if (fact->value > 0) {
        meta->rules_count = fact->value;
        meta->rules_checked = fact->extra;
        meta->rules_reasoned = fact->tokens;
    }
    meta->example_results = fact->role;
    if (fact->place > meta->examples_count) meta->examples_count = fact->place;
    return ITEMSIM_OK;
}

static itemsim_error fold_paper_marked(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (fact->screen_size > ITEMSIM_SCREEN_DESKTOP || fact->theme > ITEMSIM_THEME_DARK) return ITEMSIM_E_BAD_FACT;
    meta->last_mark_size = fact->screen_size;
    meta->last_mark_theme = fact->theme;
    state->marks_seen = state->marks_seen + 1u;
    return ITEMSIM_OK;
}

static itemsim_error fold_review_wanted(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact,
                                        readers_answer *readers) {
    uint32_t mods = fact->value == 0 ? 1u : fact->value;
    readers_change change = {
        .author = {.number = fact->extra == 0 ? 1u : fact->extra, .model = ITEMSIM_MODEL_FIRST},
        .modules = mods,
        .code_modules = mods,
        .contract = fact->flag_first ? READERS_YES : READERS_NO,
        .guards = fact->flag_second ? READERS_GUARDS_LOOSER : READERS_GUARDS_UNTOUCHED,
    };
    if (readers_of_change(&change, readers) != READERS_LISTED) return ITEMSIM_E_BAD_FACT;
    meta->readers_class = readers->class;
    meta->readers_wanted = readers->wanted;
    state->reviews_listed = state->reviews_listed + 1u;
    state->readers_tasks = state->readers_tasks + readers->count;
    return ITEMSIM_OK;
}

void itemsim_forget_approval(itemsim_item_meta *meta) {
    meta->person_approved = false;
    meta->approved_ask = 0;
    meta->approval_ask = 0;
}

void itemsim_not_live(itemsim_item_meta *meta) {
    meta->live_for_one = false;
    meta->on_copy = false;
    meta->live_others = false;
    meta->share_started = false;
    itemsim_forget_approval(meta);
}

static itemsim_error fold_release_ordered(const itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (fact->flag_third) return ITEMSIM_E_EARLY_RELEASE;
    if (itemsim_waits_for_yes(state, meta)) return ITEMSIM_E_UNAPPROVED;
    if (!meta->one_person && !fact->flag_second) return ITEMSIM_E_BAD_FACT;
    itemsim_not_live(meta);
    meta->one_person = meta->one_person && !fact->flag_second;
    meta->on_copy = fact->flag_second;
    meta->live_for_one = !fact->flag_second;
    meta->share_started = fact->flag_fourth;
    return ITEMSIM_OK;
}

static itemsim_error fold_release_ended(const itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    itemsim_error err = fact->flag_third ? itemsim_check_examples(meta) : ITEMSIM_OK;
    if (err != ITEMSIM_OK) return err;
    if (fact->flag_third && !itemsim_may_reach_others(state, meta)) return ITEMSIM_E_UNAPPROVED;
    meta->live_others = fact->flag_third;
    return ITEMSIM_OK;
}

static itemsim_error fold_release(const itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (fact->kind == ITEMSIM_FACT_RELEASE_ORDERED) return fold_release_ordered(state, meta, fact);
    if (fact->kind == ITEMSIM_FACT_RELEASE_ENDED) return fold_release_ended(state, meta, fact);
    if (fact->kind == ITEMSIM_FACT_RELEASE_STOPPED) {
        itemsim_not_live(meta);
        meta->release_stopped = meta->release_stopped + 1u;
    }
    return ITEMSIM_OK;
}

itemsim_error itemsim_fold_paper_or_release(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (fact->kind == ITEMSIM_FACT_PAPER_CHECKED) return fold_paper_checked(state, meta, fact);
    if (fact->kind == ITEMSIM_FACT_PAPER_MARKED) return fold_paper_marked(state, meta, fact);
    if (fact->kind == ITEMSIM_FACT_PAPER_REVIEW_WANTED) return fold_review_wanted(state, meta, fact, &scratch->readers_scratch);
    if (fact->kind == ITEMSIM_FACT_FAULT_CLOSED) {
        meta->guard_proven = true;
        return ITEMSIM_OK;
    }
    return fold_release(state, meta, fact);
}
