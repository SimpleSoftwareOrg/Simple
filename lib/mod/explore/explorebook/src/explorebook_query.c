#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

void explorebook_state_init(explorebook_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
    state->book.limit = EXPLOREBOOK_DEFAULT_LIMIT;
    state->book.all_off = 1;
    state->book.initialized = 1;
}

uint32_t explorebook_effective_limit(const explorebook_book *book) {
    return book->limit == 0 ? EXPLOREBOOK_DEFAULT_LIMIT : book->limit;
}

bool explorebook_is_all_off(const explorebook_book *book) {
    return book->initialized == 0 || book->all_off != 0;
}

bool explorebook_is_person(uint8_t caller) {
    return caller == EXPLORE_CALLER_PERSON;
}

bool explorebook_rule_matches(const explorebook_rule_row *row, const explorebook_rule_ref *ref) {
    uint32_t target = ref->rule_family == EXPLORE_FAMILY_APP ? ref->target : 0;
    if (row->used == 0 || row->rule_part != ref->rule_part) return false;
    return row->rule_family == ref->rule_family && row->rule_number == ref->rule_number && row->target == target;
}

bool explorebook_target_is_on(const explorebook_book *book, uint32_t target) {
    if (book == NULL || explorebook_is_all_off(book) || book->limit_paused != 0) return false;
    uint32_t target_idx = explorebook_target_index(book, target);
    if (target_idx == EXPLOREBOOK_NO_INDEX) return true;
    return book->targets[target_idx].person_paused == 0 && book->targets[target_idx].sim_paused == 0;
}

bool explorebook_version_is_on(const explorebook_book *book, uint64_t version) {
    uint32_t version_idx = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_version_index(book, version);
    return version_idx != EXPLOREBOOK_NO_INDEX && book->versions[version_idx].is_on != 0;
}

const explorebook_target_row *explorebook_find_target(const explorebook_book *book, uint32_t target) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_target_index(book, target);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->targets[index];
}

const explorebook_version_row *explorebook_find_version(const explorebook_book *book, uint64_t version) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_version_index(book, version);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->versions[index];
}

const explorebook_rule_row *explorebook_find_rule(const explorebook_book *book, const explorebook_rule_ref *ref) {
    uint32_t index = (book == NULL || ref == NULL) ? EXPLOREBOOK_NO_INDEX : explorebook_rule_index(book, ref);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->rules[index];
}

const explorebook_cause_row *explorebook_find_cause(const explorebook_book *book, uint64_t cause) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_cause_index(book, cause);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->causes[index];
}

const explorebook_case_row *explorebook_find_open_case(const explorebook_book *book, uint64_t case_number) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_case_index(book, case_number);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->cases[index];
}

const explorebook_wait_row *explorebook_find_wait_by_find(const explorebook_book *book, uint64_t find) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_wait_index_by_find(book, find);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->waits[index];
}

const explorebook_wait_row *explorebook_find_wait_by_cause(const explorebook_book *book, uint64_t cause) {
    uint32_t index = book == NULL ? EXPLOREBOOK_NO_INDEX : explorebook_wait_index_by_cause(book, cause);
    return index == EXPLOREBOOK_NO_INDEX ? NULL : &book->waits[index];
}

uint8_t explorebook_rule_status(const explorebook_book *book, const explorebook_rule_ref *ref) {
    if (book == NULL || ref == NULL) return 0;
    uint32_t target_idx = explorebook_target_index(book, ref->target);
    uint32_t rule_idx = explorebook_rule_index(book, ref);
    if (target_idx == EXPLOREBOOK_NO_INDEX || rule_idx == EXPLOREBOOK_NO_INDEX) return 0;
    return explorebook_get_coverage(book, target_idx, rule_idx);
}

explorebook_list_reason explorebook_listing_of(const explorebook_cause_row *row, const explorebook_version_row *ver) {
    if (ver->is_on == 0) return EXPLOREBOOK_LIST_VERSION_OFF;
    if (row == NULL) return EXPLOREBOOK_LIST_YES;
    if (row->has_wait != 0) return EXPLOREBOOK_LIST_ALREADY_WAITING;
    if (row->has_open != 0) return EXPLOREBOOK_LIST_ALREADY_OPEN;
    if (row->has_checked != 0) return EXPLOREBOOK_LIST_HAS_CHECKED;
    if (row->has_closed == 0) return EXPLOREBOOK_LIST_YES;
    bool newer = explorebook_version_newer_than_close(row, ver->app_first, ver->screens_first);
    return newer ? EXPLOREBOOK_LIST_YES : EXPLOREBOOK_LIST_QUIET;
}

static explorebook_list_reason answer_list(const explorebook_book *book, const explorebook_list_ask *ask) {
    if (book == NULL || ask == NULL || !explorebook_target_is_on(book, ask->target)) return EXPLOREBOOK_LIST_PAUSED;
    const explorebook_version_row *ver = explorebook_find_version(book, ask->version);
    if (ver == NULL) return EXPLOREBOOK_LIST_VERSION_UNKNOWN;
    explorebook_list_reason listing = explorebook_listing_of(explorebook_find_cause(book, ask->cause), ver);
    if (listing != EXPLOREBOOK_LIST_YES) return listing;
    bool full = explorebook_wait_slot(book, ask->target) == EXPLOREBOOK_NO_INDEX;
    return full ? EXPLOREBOOK_LIST_FULL : EXPLOREBOOK_LIST_YES;
}

bool explorebook_would_list(const explorebook_book *book, const explorebook_list_ask *ask,
                            explorebook_list_reason *reason) {
    explorebook_list_reason answer = answer_list(book, ask);
    if (reason != NULL) *reason = answer;
    return answer == EXPLOREBOOK_LIST_YES;
}

clockwake_need explorebook_need(const explorebook_book *book, int64_t time_us) {
    clockwake_need none = {0, false};
    if (book == NULL || !explorebook_has_pending_rule(book)) return none;
    return clockwake_data(0, time_us != INT64_MIN);
}
