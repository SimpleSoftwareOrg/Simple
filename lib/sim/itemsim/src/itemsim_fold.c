#include "lib/sim/itemsim/src/itemsim_internal.h"

#include <string.h>

#include "lib/base/core/units.h"

enum { DEFAULT_LIMIT_MINUTES = 240, MILLIS_PER_MINUTE = CORE_SECONDS_PER_MINUTE * CORE_MILLIS_PER_SECOND };

static bool stage_needs_approval_page(stagetable_step stage) {
    return stage == STAGETABLE_APPROVAL || stage == STAGETABLE_TO_MORE_PEOPLE;
}

static itemsim_error check_move_rules(const itemsim_state *state, const itemsim_item_meta *meta, stagetable_step stage) {
    itemsim_error err = ITEMSIM_OK;
    if (itemsim_waits_for_yes(state, meta)) return ITEMSIM_E_UNAPPROVED;
    if (itemsim_is_building(stage)) err = itemsim_check_item_screen(meta, state->minute);
    if (stage_needs_approval_page(stage)) err = itemsim_check_examples(meta);
    if (err != ITEMSIM_OK || stage != STAGETABLE_TO_MORE_PEOPLE) return err;
    return itemsim_may_reach_others(state, meta) ? ITEMSIM_OK : ITEMSIM_E_UNAPPROVED;
}

static void fill_open_item(itembook_item *entry, const itemsim_fact *fact) {
    memset(entry, 0, sizeof *entry);
    entry->key = itemsim_key(fact->item);
    entry->parent = itemsim_key(fact->parent);
    entry->points_back = itemsim_key(fact->points_back);
    entry->cause = fact->cause;
    entry->cause_kind = fact->cause == 0 ? 0u : 1u;
    entry->project = 1;
    entry->kind = fact->item_kind == 0 ? ITEMBOOK_WISH : fact->item_kind;
    entry->origin = fact->origin == 0 ? ITEMBOOK_OWNER : fact->origin;
    entry->sight = fact->sight;
    entry->table = fact->table_kind == 0 ? STAGETABLE_FULL : fact->table_kind;
}

static itembook_origin origin_of(const itembook *book, const itembook_key *key) {
    const itembook_row *row = itembook_find(book, key);
    return row == 0 ? ITEMBOOK_OWNER : row->item.origin;
}

static itembook_origin worse_origin(itembook_origin left, itembook_origin right) {
    return left > right ? left : right;
}

static itemsim_error check_open(const itembook_item *entry, const itemsim_fact *fact) {
    const stagetable *table = stagetable_of(entry->table);
    if (table == 0) return ITEMSIM_E_BAD_FACT;
    if (entry->origin == ITEMBOOK_FACTORY && fact->parent == 0 && fact->paper == 0) return ITEMSIM_E_BAD_FACT;
    if (fact->stage == STAGETABLE_NOWHERE || fact->stage == table->own.rows[0].stage) return ITEMSIM_OK;
    return stagetable_row_of(table, fact->stage) == 0 ? ITEMSIM_E_WAITS_FOR_NOTHING : ITEMSIM_E_BAD_STAGE;
}

static void init_open_meta(itemsim_item_meta *meta, const itembook_item *entry, const itemsim_fact *fact, bool needs_yes) {
    meta->open = true;
    meta->table_kind = entry->table;
    meta->stage = stagetable_of(entry->table)->own.rows[0].stage;
    meta->parent = fact->parent;
    meta->points_back = fact->points_back;
    meta->has_screen = fact->flag_first;
    meta->one_person = !fact->flag_second;
    meta->needs_yes = needs_yes;
}

static itembook_answer open_in_book(const itembook *book, const itembook_item *entry, const itemsim_fact *fact) {
    itembook_key park = itemsim_key(fact->other);
    if (entry->kind == ITEMBOOK_GOAL && fact->other != 0) return itembook_goal_opened(book, entry, &park);
    return itembook_opened(book, entry);
}

static itemsim_error fold_item_open(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itembook book = itemsim_book_of(state);
    itembook_item *entry = &scratch->item_scratch;
    itembook_origin read;
    itemsim_error err;
    if (state->meta_count >= ITEMSIM_ROWS) return ITEMSIM_E_LOG_FULL;
    fill_open_item(entry, fact);
    err = check_open(entry, fact);
    if (err != ITEMSIM_OK) return err;
    read = worse_origin(entry->origin, origin_of(&book, &entry->points_back));
    entry->origin = worse_origin(read, origin_of(&book, &entry->parent));
    if (open_in_book(&book, entry, fact).rc != ITEMBOOK_APPLIED) return ITEMSIM_E_BOOK_REFUSED;
    init_open_meta(itemsim_meta_get(state, fact->item), entry, fact, read == ITEMBOOK_FOREIGN);
    return ITEMSIM_OK;
}

static stagetable_kind next_table_kind(const itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (fact->table_kind != STAGETABLE_NO_KIND && fact->table_kind != meta->table_kind) return fact->table_kind;
    if (fact->flag_first && meta->table_kind == STAGETABLE_SMALL) {
        stagetable_facts grew = {.event = STAGETABLE_YES};
        return stagetable_grown((stagetable_place){STAGETABLE_SMALL, meta->stage}, &grew).kind;
    }
    return meta->table_kind;
}

static void record_move_stage(itemsim_item_meta *meta, stagetable_step stage) {
    meta->stage = stage;
    if (stage == STAGETABLE_LOOK_AT_DRAWINGS) {
        meta->mockups_ask = 0;
        meta->mockups_asked = false;
        meta->mockups_looked = false;
        meta->mockups_nobody_looked = false;
    }
}

static itemsim_error check_table_growth(const itemsim_item_meta *meta, const itemsim_fact *fact, stagetable_kind target) {
    stagetable_facts grew = {.event = STAGETABLE_YES};
    stagetable_place place;
    if (!fact->flag_first || meta->table_kind != STAGETABLE_SMALL || target != STAGETABLE_FULL) return ITEMSIM_E_BAD_STAGE;
    place = stagetable_grown((stagetable_place){STAGETABLE_SMALL, meta->stage}, &grew);
    return place.kind == target && fact->stage == place.stage ? ITEMSIM_OK : ITEMSIM_E_BAD_STAGE;
}

static itemsim_error check_stage_transition(const itemsim_item_meta *meta, const itemsim_fact *fact, stagetable_kind target) {
    const stagetable *table = stagetable_of(meta->table_kind);
    stagetable_step allowed;
    if (table == 0) return ITEMSIM_E_WAITS_FOR_NOTHING;
    if (target != meta->table_kind) return check_table_growth(meta, fact, target);
    allowed = stagetable_next(table, meta->stage, fact->stage_answer);
    if (allowed == STAGETABLE_AGAIN) return fact->stage == meta->stage ? ITEMSIM_OK : ITEMSIM_E_BAD_STAGE;
    return allowed == fact->stage ? ITEMSIM_OK : ITEMSIM_E_BAD_STAGE;
}

static itemsim_error apply_table_move(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact, stagetable_kind target) {
    itembook book = itemsim_book_of(state);
    if (target != meta->table_kind) {
        itembook_move move = {.item = itemsim_key(fact->item), .table = target};
        if (itembook_moved(&book, &move) != ITEMBOOK_APPLIED) return ITEMSIM_E_BOOK_REFUSED;
        meta->table_kind = target;
    }
    record_move_stage(meta, fact->stage);
    return ITEMSIM_OK;
}

static itemsim_error fold_item_move(itemsim_state *state, const itemsim_fact *fact) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    stagetable_kind target;
    itemsim_error err = ITEMSIM_OK;
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (!stagetable_is_stage(fact->stage)) return ITEMSIM_E_WAITS_FOR_NOTHING;
    target = next_table_kind(meta, fact);
    err = check_stage_transition(meta, fact, target);
    if (err == ITEMSIM_OK) err = check_move_rules(state, meta, fact->stage);
    return err != ITEMSIM_OK ? err : apply_table_move(state, meta, fact, target);
}

static itemsim_error close_item_asks(itemsim_state *state, uint64_t item) {
    askbook_fact close_asks = {.kind = ASKBOOK_ITEM_CLOSED,
                               .item = {.seq = item, .cluster = 1, .epoch = 1},
                               .time_s = (uint64_t)state->minute * CORE_SECONDS_PER_MINUTE};
    askbook_rc ask_rc = askbook_apply(&state->asks, &close_asks);
    return (ask_rc == ASKBOOK_APPLIED || ask_rc == ASKBOOK_NOTHING_OPEN) ? ITEMSIM_OK : ITEMSIM_E_ASK_REFUSED;
}

static bool close_is_finished(itembook_how how) {
    return how == ITEMBOOK_DONE || how == ITEMBOOK_APPROVED;
}

static itemsim_error check_close_rules(const itemsim_state *state, const itemsim_item_meta *meta, itembook_how how) {
    if (!close_is_finished(how)) return ITEMSIM_OK;
    if (meta->paused) return ITEMSIM_E_BAD_STAGE;
    if (meta->table_kind == STAGETABLE_INCIDENT && !meta->guard_proven) return ITEMSIM_E_UNAPPROVED;
    if (itemsim_waits_for_yes(state, meta)) return ITEMSIM_E_UNAPPROVED;
    if (how == ITEMBOOK_APPROVED && !itemsim_has_person_approval(state, meta->item)) return ITEMSIM_E_UNAPPROVED;
    return itemsim_check_examples(meta);
}

static itemsim_error fold_item_closed(itemsim_state *state, const itemsim_fact *fact) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    itembook book = itemsim_book_of(state);
    itembook_close close_fact = {.item = itemsim_key(fact->item), .other = itemsim_key(fact->other),
                                 .version = {.number = 1, .kind = 1},
                                 .time_ms = (uint64_t)state->minute * MILLIS_PER_MINUTE, .how = fact->close_how};
    itemsim_error err = ITEMSIM_OK;
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    err = check_close_rules(state, meta, close_fact.how);
    if (err != ITEMSIM_OK) return err;
    if (itembook_closed(&book, &close_fact) != ITEMBOOK_APPLIED) return ITEMSIM_E_BOOK_REFUSED;
    err = close_item_asks(state, fact->item);
    if (err != ITEMSIM_OK) return err;
    folderhold_free(&state->folders, fact->item);
    meta->open = false;
    meta->seen_outside = fact->value;
    itemsim_forget_steps(state, fact->item);
    return ITEMSIM_OK;
}

static itemsim_error fold_folders(itemsim_state *state, const itemsim_fact *fact) {
    core_str_t path = itemsim_folder_path(fact->folder_slot);
    folderhold_wish wish;
    if (path.len == 0) return ITEMSIM_E_FOLDER_REFUSED;
    wish = (folderhold_wish){.owner = fact->item,
                             .paths = &path,
                             .count = 1,
                             .kind = fact->flag_first ? FOLDERHOLD_RESERVED : FOLDERHOLD_EXPECTED};
    if (fact->flag_second) {
        folderhold_free_kind(&state->folders, fact->item, wish.kind);
        return ITEMSIM_OK;
    }
    return folderhold_take(&state->folders, &wish).rc == FOLDERHOLD_TAKEN ? ITEMSIM_OK : ITEMSIM_E_FOLDER_REFUSED;
}

static void apply_up_changes(itemsim_state *state, const itemup_answer *up) {
    for (uint32_t index = 0; index < up->count; index++) {
        itemsim_item_meta *target = itemsim_meta_find_mut(state, up->changes[index].item.seq);
        if (target == 0) continue;
        if (up->changes[index].act == ITEMUP_PAUSES) target->paused = true;
        if (up->changes[index].act == ITEMUP_DESIGNS_AGAIN) target->needs_redesign = true;
    }
}

static itemsim_error apply_up_result(itemsim_state *state, itemsim_item_meta *meta, const itemup_answer *up) {
    if (up->word <= ITEMUP_UNKNOWN_PROBLEM) return ITEMSIM_E_BOOK_REFUSED;
    meta->up_count = up->trouble.ups;
    meta->up_word = up->word;
    if (up->word == ITEMUP_GOES_UP) state->up_escalations = state->up_escalations + 1u;
    if (up->word == ITEMUP_ASKS) {
        meta->waits_for_owner = true;
        state->up_asks = state->up_asks + 1u;
    }
    apply_up_changes(state, up);
    return ITEMSIM_OK;
}

static itemsim_error fold_undone(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact, itemsim_runner *scratch) {
    itembook book = itemsim_book_of(state);
    const stagetable *table = stagetable_of(meta->table_kind);
    stagetable_step undone_stage = table == 0 ? STAGETABLE_NOWHERE : stagetable_undone(table, meta->stage);
    if (fact->flag_first) {
        itemup_trouble trouble = {.item = itemsim_key(fact->item), .problem = ITEMUP_NOT_POSSIBLE,
                                  .ups = meta->up_count, .proof = {.kind = ITEMUP_FAILING_EXAMPLE, .example = 1}};
        itemsim_error err = ITEMSIM_OK;
        itemup_raised(&book, &trouble, &scratch->up_scratch);
        err = apply_up_result(state, meta, &scratch->up_scratch);
        if (err != ITEMSIM_OK) return err;
    }
    if (stagetable_is_stage(undone_stage)) meta->stage = undone_stage;
    meta->undone_count = meta->undone_count + 1u;
    itemsim_not_live(meta);
    state->undones_seen = state->undones_seen + 1u;
    return ITEMSIM_OK;
}

static itemsim_error fold_book_limit_or_need(itemsim_state *state, const itemsim_fact *fact) {
    itembook book = itemsim_book_of(state);
    if (fact->kind == ITEMSIM_FACT_ITEM_LIMITED) {
        itembook_limit limit = {.item = itemsim_key(fact->item),
                                .tokens = fact->limit_tokens,
                                .money = UINT64_MAX,
                                .minutes = fact->value == 0 ? DEFAULT_LIMIT_MINUTES : fact->value};
        return itembook_limited(&book, &limit) == ITEMBOOK_APPLIED ? ITEMSIM_OK : ITEMSIM_E_BOOK_REFUSED;
    }
    itembook_need need = {.item = itemsim_key(fact->item),
                          .other = itemsim_key(fact->other),
                          .why = fact->value == 0 ? 1u : fact->value,
                          .waits = fact->flag_first};
    return itembook_needs(&book, &need) == ITEMBOOK_APPLIED ? ITEMSIM_OK : ITEMSIM_E_BOOK_REFUSED;
}

static itemsim_error apply_book_meta(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact, itemsim_runner *scratch) {
    if (fact->kind == ITEMSIM_FACT_ITEM_COUNTED) {
        if (fact->report_kind == ITEMSIM_REPORT_NONE || fact->report_kind > ITEMSIM_REPORT_NOTE) return ITEMSIM_E_BAD_FACT;
        meta->report_kind = fact->report_kind;
        meta->seen_count = meta->seen_count + 1u;
    }
    if (fact->kind == ITEMSIM_FACT_ITEM_HELD) {
        meta->held_active = true;
        state->holds_seen = state->holds_seen + 1u;
    }
    if (fact->kind == ITEMSIM_FACT_ITEM_HOLD_ENDED) meta->held_active = false;
    if (fact->kind == ITEMSIM_FACT_ITEM_UNDONE) return fold_undone(state, meta, fact, scratch);
    return ITEMSIM_OK;
}

static itemsim_error fold_book_extra(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (fact->kind == ITEMSIM_FACT_ITEM_LIMITED || fact->kind == ITEMSIM_FACT_ITEM_NEEDS) return fold_book_limit_or_need(state, fact);
    if (fact->kind == ITEMSIM_FACT_ITEM_FOLDERS) return fold_folders(state, fact);
    if (fact->kind == ITEMSIM_FACT_ITEM_RANKED) {
        itemsim_fold_ranked(state, meta, fact);
        return ITEMSIM_OK;
    }
    return apply_book_meta(state, meta, fact, scratch);
}

static itemsim_error fold_item_group(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    if (fact->kind == ITEMSIM_FACT_ITEM_OPENED) return fold_item_open(state, fact, scratch);
    if (fact->kind == ITEMSIM_FACT_ITEM_MOVED) return fold_item_move(state, fact);
    if (fact->kind == ITEMSIM_FACT_ITEM_STEP_WANTED) return itemsim_fold_step_wanted(state, fact);
    if (fact->kind == ITEMSIM_FACT_ITEM_STEP_ENDED || fact->kind == ITEMSIM_FACT_ITEM_STEP_STOPPED) {
        return itemsim_fold_step_ended(state, fact);
    }
    if (fact->kind == ITEMSIM_FACT_ITEM_CLOSED) return fold_item_closed(state, fact);
    return fold_book_extra(state, fact, scratch);
}

static itemsim_error dispatch_fact(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    if (fact->kind >= ITEMSIM_FACT_ITEM_ASKED && fact->kind <= ITEMSIM_FACT_ITEM_CLOSED) return fold_item_group(state, fact, scratch);
    if (fact->kind >= ITEMSIM_FACT_ASK_WANTED && fact->kind <= ITEMSIM_FACT_ASK_GRANT_ENDED) return itemsim_fold_ask_group(state, fact, scratch);
    return itemsim_fold_paper_or_release(state, fact, scratch);
}

itemsim_error itemsim_fold(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_error err = ITEMSIM_OK;
    uint32_t old_minute;
    if (state == 0 || fact == 0 || scratch == 0 || itemsim_fact_spec_of(fact->kind) == 0) return ITEMSIM_E_BAD_FACT;
    old_minute = state->minute;
    if (fact->minute >= state->minute) state->minute = fact->minute;
    err = dispatch_fact(state, fact, scratch);
    if (err != ITEMSIM_OK) {
        state->minute = old_minute;
        return err;
    }
    state->fact_count = state->fact_count + 1u;
    return ITEMSIM_OK;
}
