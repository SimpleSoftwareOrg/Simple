#include "lib/sim/itemsim/src/itemsim_internal.h"

#include <string.h>

enum { SECONDS_OF_A_STEP = 60 };

bool itemsim_is_building(stagetable_step stage) {
    return stage == STAGETABLE_BUILD || stage == STAGETABLE_REPAIR;
}

static itemsim_step_slot *find_step(itemsim_state *state, uint64_t item, uint64_t step) {
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        itemsim_step_slot *slot = &state->steps[index];
        if (slot->active && slot->item == item && slot->step == step) return slot;
    }
    return 0;
}

static bool has_step(const itemsim_state *state, uint64_t item) {
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        if (state->steps[index].active && state->steps[index].item == item) return true;
    }
    return false;
}

void itemsim_forget_steps(itemsim_state *state, uint64_t item) {
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        if (state->steps[index].item == item) memset(&state->steps[index], 0, sizeof state->steps[index]);
    }
}

static itemsim_item_meta *root_of(itemsim_state *state, itemsim_item_meta *meta) {
    itemsim_item_meta *above = itemsim_meta_find_mut(state, meta->parent);
    while (above != 0) {
        meta = above;
        above = itemsim_meta_find_mut(state, meta->parent);
    }
    return meta;
}

static bool design_is_read(const itemsim_state *state, const itemsim_item_meta *meta) {
    while (meta != 0) {
        if (meta->design_read) return true;
        meta = itemsim_meta_find(state, meta->parent);
    }
    return false;
}

static itemorder_row order_row(itemsim_state *state, itemsim_item_meta *meta, stagetable_step stage) {
    itembook book = itemsim_book_of(state);
    itembook_key key = itemsim_key(meta->item);
    const itembook_row *row = itembook_find(&book, &key);
    return (itemorder_row){.number = meta->item,
                           .tree = root_of(state, meta)->item,
                           .person_level = meta->person_level,
                           .agent_level = meta->agent_level,
                           .stage = itemsim_is_building(stage) ? ITEMORDER_BUILDING : ITEMORDER_OTHER_STEP,
                           .waits_for_person = meta->waits_for_owner || itemsim_waits_for_yes(state, meta),
                           .waits_for_item = itembook_waits(&book, &key),
                           .folders_held = meta->folders_held,
                           .open_children = row != 0 ? row->open_children : 0u,
                           .last_level = row != 0 && row->children == 0,
                           .design_read = stage != STAGETABLE_BUILD || design_is_read(state, meta)};
}

static bool may_be_early(itemsim_state *state, itemsim_item_meta *meta, const itemorder_row *row) {
    uint64_t early = root_of(state, meta)->early_item;
    return meta->parent != 0 && row->last_level && (early == 0 || early == meta->item);
}

static itemsim_error check_ready(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact, itemorder_row *row) {
    itemorder_reason reason;
    row->early = fact->flag_first && may_be_early(state, meta, row);
    reason = itemorder_ready(row);
    if (reason == ITEMORDER_READY) return ITEMSIM_OK;
    if (reason == ITEMORDER_WAITS_FOR_PERSON) return ITEMSIM_E_UNAPPROVED;
    return reason == ITEMORDER_DESIGN_UNREAD ? ITEMSIM_E_DESIGN_UNREAD : ITEMSIM_E_NOT_READY;
}

static bool could_start(itemsim_state *state, itemsim_item_meta *meta) {
    itembook book = itemsim_book_of(state);
    itembook_key key = itemsim_key(meta->item);
    if (!meta->open || !meta->ranked || meta->paused || has_step(state, meta->item)) return false;
    return !itemsim_has_open_ask(state, meta) && itembook_may_start(&book, &key) == ITEMBOOK_APPLIED;
}

static itemsim_error check_order(itemsim_state *state, const itemsim_item_meta *meta, const itemorder_row *mine) {
    if (!meta->ranked) return ITEMSIM_OK;
    for (uint32_t index = 0; index < state->meta_count; index++) {
        itemsim_item_meta *other = &state->meta[index];
        itemorder_row row;
        if (other->item == meta->item || !could_start(state, other)) continue;
        row = order_row(state, other, other->stage);
        if (itemorder_ready(&row) == ITEMORDER_READY && itemorder_before(&row, mine)) return ITEMSIM_E_NOT_NEXT;
    }
    return ITEMSIM_OK;
}

static itemsim_error check_duplicate_step(const itemsim_state *state, const itemsim_fact *fact) {
    if (!state->enforce_one_step) return ITEMSIM_OK;
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        const itemsim_step_slot *slot = &state->steps[index];
        if (slot->active && slot->item == fact->item && slot->role == fact->role && slot->place == fact->place) {
            return ITEMSIM_E_DOUBLE_STEP;
        }
    }
    return ITEMSIM_OK;
}

static itemsim_step_slot *free_slot(itemsim_state *state) {
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        if (!state->steps[index].active) return &state->steps[index];
    }
    return 0;
}

static itemsim_error start_step(itemsim_state *state, const itemsim_fact *fact, stagetable_step stage) {
    itembook book = itemsim_book_of(state);
    itembook_begin begin = {.item = itemsim_key(fact->item), .step = itemsim_key(fact->step)};
    itemsim_step_slot *slot = free_slot(state);
    if (slot == 0) return ITEMSIM_E_LOG_FULL;
    if (itembook_step_started(&book, &begin) != ITEMBOOK_APPLIED) return ITEMSIM_E_BOOK_REFUSED;
    slot->item = fact->item;
    slot->step = fact->step;
    slot->role = fact->role;
    slot->place = fact->place;
    slot->stage = stage;
    slot->active = true;
    state->runs = state->runs + 1u;
    return ITEMSIM_OK;
}

static itemsim_error check_step_stage(const itemsim_state *state, const itemsim_item_meta *meta, stagetable_step stage) {
    if (meta->paused || !stagetable_is_stage(stage)) return ITEMSIM_E_BAD_STAGE;
    return itemsim_is_building(stage) ? itemsim_check_item_screen(meta, state->minute) : ITEMSIM_OK;
}

itemsim_error itemsim_fold_step_wanted(itemsim_state *state, const itemsim_fact *fact) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    stagetable_step stage;
    itemorder_row row;
    itemsim_error err;
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    stage = fact->stage == STAGETABLE_NOWHERE ? meta->stage : fact->stage;
    row = order_row(state, meta, stage);
    err = check_step_stage(state, meta, stage);
    if (err == ITEMSIM_OK) err = check_ready(state, meta, fact, &row);
    if (err == ITEMSIM_OK) err = check_duplicate_step(state, fact);
    if (err == ITEMSIM_OK) err = check_order(state, meta, &row);
    if (err == ITEMSIM_OK) err = start_step(state, fact, stage);
    if (err == ITEMSIM_OK && row.early) root_of(state, meta)->early_item = meta->item;
    return err;
}

itemsim_error itemsim_fold_step_ended(itemsim_state *state, const itemsim_fact *fact) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    itemsim_step_slot *slot = find_step(state, fact->item, fact->step);
    itembook book = itemsim_book_of(state);
    itembook_end end = {.item = itemsim_key(fact->item),
                        .step = itemsim_key(fact->step),
                        .tokens = fact->tokens,
                        .seconds = SECONDS_OF_A_STEP,
                        .costs = fact->kind == ITEMSIM_FACT_ITEM_STEP_STOPPED ? ITEMBOOK_COSTS_NO_TRY : fact->step_costs};
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (slot == 0 || itembook_step_ended(&book, &end) != ITEMBOOK_APPLIED) return ITEMSIM_E_BOOK_REFUSED;
    if (fact->kind == ITEMSIM_FACT_ITEM_STEP_ENDED && slot->stage == STAGETABLE_CRITICS && end.costs == ITEMBOOK_COSTS_NO_TRY) {
        meta->design_read = true;
    }
    memset(slot, 0, sizeof *slot);
    return ITEMSIM_OK;
}

void itemsim_fold_ranked(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact) {
    itemorder_row row;
    meta->ranked = true;
    meta->person_level = fact->order_level;
    meta->agent_level = fact->extra;
    meta->folders_held = fact->flag_second;
    row = order_row(state, meta, meta->stage);
    row.waits_for_person = row.waits_for_person || itemsim_has_open_ask(state, meta);
    meta->order_reason = itemorder_ready(&row);
    meta->order_ready = meta->order_reason == ITEMORDER_READY;
}
