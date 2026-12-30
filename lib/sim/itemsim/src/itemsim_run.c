#include "lib/sim/itemsim/src/itemsim_internal.h"

#include <string.h>

static const char *const error_names[] = {
    "OK",
    "BAD_FACT",
    "BAD_CASE",
    "LOG_FULL",
    "NO_SENDER",
    "NO_READER",
    "TABLE_UNSOUND",
    "DOUBLE_STEP",
    "WAITS_FOR_NOTHING",
    "UNAPPROVED",
    "EARLY_RELEASE",
    "SILENT_PUBLIC",
    "CLOSED_CHANGED",
    "NO_REPORT",
    "APPROVAL_MISSING_EX",
    "EARLY_SCREEN",
    "RULE_UNCHECKED",
    "REPLAY_MISMATCH",
    "BOOK_REFUSED",
    "ASK_REFUSED",
    "FOLDER_REFUSED",
    "END_MISMATCH",
    "COUNT_MISMATCH",
    "BAD_STAGE",
    "NOT_REFUSED",
    "NOT_READY",
    "DESIGN_UNREAD",
    "NOT_NEXT",
};

static const char *const end_names[] = {
    "NONE",
    "CLOSED",
    "DROPPED",
    "ALREADY_DONE",
    "DOUBLE",
    "STAYS_FOR_ONE",
    "WAITING_PERSON",
    "STILL_OPEN",
    "REPLACED",
};

static const stagetable_kind all_tables[] = {
    STAGETABLE_FULL,
    STAGETABLE_SMALL,
    STAGETABLE_PART,
    STAGETABLE_INCIDENT,
    STAGETABLE_INVESTIGATION,
    STAGETABLE_GOAL,
    STAGETABLE_HELD_TEST,
};

static const char *const folder_names[] = {
    "lib/ds/itembook",
    "lib/ds/askbook",
    "lib/view/screen",
    "lib/ds/readers",
};

itembook itemsim_book_of(itemsim_state *state) {
    return (itembook){.state = &state->items, .rows = state->rows, .capacity = ITEMSIM_ROWS, .goals = ITEMBOOK_GOALS_USUAL};
}

core_str_t itemsim_folder_path(uint32_t slot) {
    if (slot >= ITEMSIM_FOLDER_SLOTS) return (core_str_t){0};
    return core_str_from_cstr(folder_names[slot]);
}

const itemsim_item_meta *itemsim_meta_find(const itemsim_state *state, uint64_t item) {
    for (uint32_t index = 0; index < state->meta_count; index++) {
        if (state->meta[index].present && state->meta[index].item == item) return &state->meta[index];
    }
    return 0;
}

itemsim_item_meta *itemsim_meta_find_mut(itemsim_state *state, uint64_t item) {
    for (uint32_t index = 0; index < state->meta_count; index++) {
        if (state->meta[index].present && state->meta[index].item == item) return &state->meta[index];
    }
    return 0;
}

itemsim_item_meta *itemsim_meta_get(itemsim_state *state, uint64_t item) {
    itemsim_item_meta *found = itemsim_meta_find_mut(state, item);
    itemsim_item_meta *meta;
    if (found != 0) return found;
    if (state->meta_count >= ITEMSIM_ROWS) return 0;
    meta = &state->meta[state->meta_count];
    state->meta_count = state->meta_count + 1u;
    memset(meta, 0, sizeof *meta);
    meta->present = true;
    meta->item = item;
    meta->one_person = true;
    return meta;
}

void itemsim_state_init(itemsim_state *state) {
    memset(state, 0, sizeof *state);
    state->strict_program_report = true;
    state->enforce_one_step = true;
    state->enforce_approval_wait = true;
}

const char *itemsim_error_name(itemsim_error error) {
    size_t index = error;
    size_t total = sizeof error_names / sizeof error_names[0];
    return index < total ? error_names[index] : "UNKNOWN";
}

const char *itemsim_end_name(itemsim_end_kind end_kind) {
    size_t index = end_kind;
    size_t total = sizeof end_names / sizeof end_names[0];
    return index < total ? end_names[index] : "UNKNOWN";
}

static const itembook_row *find_row_const(const itemsim_state *state, uint64_t item) {
    for (uint32_t index = 0; index < ITEMSIM_ROWS; index++) {
        if (state->rows[index].item.key.seq == item) return &state->rows[index];
    }
    return 0;
}

static itemsim_end_kind end_of_how(itembook_how how) {
    if (how == ITEMBOOK_DONE || how == ITEMBOOK_APPROVED) return ITEMSIM_END_CLOSED;
    if (how == ITEMBOOK_DROPPED) return ITEMSIM_END_DROPPED;
    if (how == ITEMBOOK_ALREADY_DONE) return ITEMSIM_END_ALREADY_DONE;
    if (how == ITEMBOOK_DOUBLE) return ITEMSIM_END_DOUBLE;
    if (how == ITEMBOOK_REPLACED) return ITEMSIM_END_REPLACED;
    return ITEMSIM_END_NONE;
}

itemsim_end_kind itemsim_end_of(const itemsim_state *state, uint64_t item) {
    const itembook_row *row = find_row_const(state, item);
    const itemsim_item_meta *meta = itemsim_meta_find(state, item);
    itemsim_end_kind closed_end;
    if (row == 0 || meta == 0) return ITEMSIM_END_NONE;
    closed_end = end_of_how(row->how);
    if (closed_end != ITEMSIM_END_NONE) return closed_end;
    if (!meta->waits_for_owner && !itemsim_waits_for_yes(state, meta) && !itemsim_has_open_ask(state, meta)) return ITEMSIM_END_STILL_OPEN;
    if (meta->live_for_one && !meta->live_others && meta->stage == STAGETABLE_APPROVAL) return ITEMSIM_END_STAYS_FOR_ONE;
    return ITEMSIM_END_WAITING_PERSON;
}

static itemsim_error check_tables(const itemsim_runner *runner) {
    size_t total = sizeof all_tables / sizeof all_tables[0];
    for (size_t index = 0; index < total; index++) {
        const stagetable *planted = runner->tables[all_tables[index]];
        itemsim_error err = itemsim_check_table(planted != 0 ? planted : stagetable_of(all_tables[index]));
        if (err != ITEMSIM_OK) return err;
    }
    return ITEMSIM_OK;
}

static itemsim_error check_specs(const itemsim_runner *runner) {
    if (runner->specs != 0) return itemsim_check_facts(runner->specs, runner->spec_count);
    return itemsim_check_facts(itemsim_fact_specs(), itemsim_fact_count());
}

static bool same_states(const itemsim_runner *runner) {
    return memcmp(&runner->state, &runner->replay, sizeof runner->state) == 0;
}

static bool fold_again(itemsim_runner *runner, itemsim_fold_way fold) {
    itemsim_state_init(&runner->replay);
    for (uint32_t index = 0; index < runner->log_count; index++) {
        if (fold(&runner->replay, &runner->log[index], runner) != ITEMSIM_OK) return false;
    }
    return same_states(runner);
}

static itemsim_error check_after(itemsim_runner *runner, const itemsim_fact *fact, itemsim_fold_way fold) {
    itemsim_error err = itemsim_check_closed(&runner->replay, &runner->state);
    if (err == ITEMSIM_OK) err = itemsim_check_invariants(&runner->state);
    if (err != ITEMSIM_OK) return err;
    runner->log[runner->log_count] = *fact;
    runner->log_count = runner->log_count + 1u;
    return fold_again(runner, fold) ? ITEMSIM_OK : ITEMSIM_E_REPLAY_MISMATCH;
}

static itemsim_error run_fact(itemsim_runner *runner, const itemsim_fact *fact, itemsim_fold_way fold) {
    itemsim_error err;
    if (runner->log_count >= ITEMSIM_LOG_MOST) return ITEMSIM_E_LOG_FULL;
    err = fold(&runner->state, fact, runner);
    if (fact->refused != ITEMSIM_OK) return err == fact->refused && same_states(runner) ? ITEMSIM_OK : ITEMSIM_E_NOT_REFUSED;
    return err == ITEMSIM_OK ? check_after(runner, fact, fold) : err;
}

static itemsim_error run_steps(itemsim_runner *runner, const itemsim_case *entry, itemsim_result *result) {
    itemsim_fold_way fold = runner->fold != 0 ? runner->fold : itemsim_fold;
    for (size_t index = 0; index < entry->fact_count; index++) {
        itemsim_error err = run_fact(runner, &entry->facts[index], fold);
        if (err != ITEMSIM_OK) return err;
        if (entry->facts[index].refused != ITEMSIM_OK) result->refusals = result->refusals + 1u;
    }
    result->replay_ok = true;
    return ITEMSIM_OK;
}

static itemsim_error finish_case(const itemsim_runner *runner, const itemsim_case *entry, itemsim_result *result) {
    result->facts = runner->state.fact_count;
    result->questions = runner->state.questions;
    result->runs = runner->state.runs;
    result->actual_end = itemsim_end_of(&runner->state, entry->primary_item);
    if (result->actual_end != entry->expected_end) return ITEMSIM_E_END_MISMATCH;
    if (result->questions != entry->expected_questions || result->runs != entry->expected_runs) return ITEMSIM_E_COUNT_MISMATCH;
    return ITEMSIM_OK;
}

itemsim_result itemsim_run_case(itemsim_runner *runner, const itemsim_case *entry) {
    itemsim_result result;
    memset(&result, 0, sizeof result);
    if (runner == 0 || entry == 0 || entry->facts == 0) {
        result.error = ITEMSIM_E_BAD_CASE;
        return result;
    }
    result.case_number = entry->number;
    result.error = check_specs(runner);
    if (result.error == ITEMSIM_OK) result.error = check_tables(runner);
    if (result.error != ITEMSIM_OK) return result;
    itemsim_state_init(&runner->state);
    itemsim_state_init(&runner->replay);
    runner->log_count = 0;
    result.error = run_steps(runner, entry, &result);
    if (result.error == ITEMSIM_OK) result.error = finish_case(runner, entry, &result);
    runner->last_error = result.error;
    return result;
}

size_t itemsim_case_count(void) {
    size_t first_count = 0;
    size_t second_count = 0;
    const itemsim_case *first = itemsim_cases_first(&first_count);
    const itemsim_case *second = itemsim_cases_second(&second_count);
    return (first == NULL ? 0 : first_count) + (second == NULL ? 0 : second_count);
}

const itemsim_case *itemsim_case_of(uint32_t number) {
    size_t first_count = 0;
    size_t second_count = 0;
    const itemsim_case *first = itemsim_cases_first(&first_count);
    const itemsim_case *second = itemsim_cases_second(&second_count);
    for (size_t index = 0; index < first_count; index++) {
        if (first[index].number == number) return &first[index];
    }
    for (size_t index = 0; index < second_count; index++) {
        if (second[index].number == number) return &second[index];
    }
    return 0;
}

uint32_t itemsim_run_all(itemsim_runner *runner, itemsim_result *results, size_t capacity) {
    size_t total = itemsim_case_count();
    size_t limit = total < capacity ? total : capacity;
    uint32_t passed = 0;
    uint32_t number = 1u;
    for (size_t index = 0; index < limit; index++) {
        results[index] = itemsim_run_case(runner, itemsim_case_of(number));
        number = number + 1u;
        if (results[index].error == ITEMSIM_OK) passed++;
    }
    return passed;
}
