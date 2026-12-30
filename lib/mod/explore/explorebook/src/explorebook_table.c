#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

uint32_t explorebook_target_index(const explorebook_book *book, uint32_t target) {
    if (target == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_TARGETS; index++) {
        if (book->targets[index].used != 0 && book->targets[index].target == target) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_version_index(const explorebook_book *book, uint64_t version) {
    if (version == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS; index++) {
        if (book->versions[index].used != 0 && book->versions[index].version == version) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_rule_index(const explorebook_book *book, const explorebook_rule_ref *ref) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_RULES; index++) {
        if (explorebook_rule_matches(&book->rules[index], ref)) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_cause_index(const explorebook_book *book, uint64_t cause) {
    if (cause == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        if (book->causes[index].used != 0 && book->causes[index].cause == cause) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_case_index(const explorebook_book *book, uint64_t case_number) {
    if (case_number == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CASES; index++) {
        if (book->cases[index].used != 0 && book->cases[index].case_number == case_number) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_wait_index_by_find(const explorebook_book *book, uint64_t find) {
    if (find == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) {
        if (book->waits[index].used != 0 && book->waits[index].find == find) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

uint32_t explorebook_wait_index_by_cause(const explorebook_book *book, uint64_t cause) {
    if (cause == 0) return EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) {
        if (book->waits[index].used != 0 && book->waits[index].cause == cause) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

static bool proof_names_version(const explorebook_book *book, uint64_t version) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        const explorebook_cause_row *row = &book->causes[index];
        if (row->used != 0 && row->has_checked != 0 && row->last_find_version == version) return true;
    }
    return false;
}

static bool version_in_use(const explorebook_book *book, const explorebook_version_row *row) {
    if (row->is_on != 0 || row->live != 0) return true;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) {
        if (book->waits[index].used != 0 && book->waits[index].version == row->version) return true;
    }
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CASES; index++) {
        if (book->cases[index].used != 0 && book->cases[index].version == row->version) return true;
    }
    return proof_names_version(book, row->version);
}

static bool target_in_use(const explorebook_book *book, const explorebook_target_row *target) {
    if (target->person_paused != 0 || target->sim_paused != 0) return true;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS; index++) {
        const explorebook_version_row *row = &book->versions[index];
        if (row->used != 0 && row->target == target->target && version_in_use(book, row)) return true;
    }
    return false;
}

uint32_t explorebook_target_slot(const explorebook_book *book, uint32_t target) {
    uint32_t best = explorebook_target_index(book, target);
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_TARGETS && best == EXPLOREBOOK_NO_INDEX; index++) {
        if (book->targets[index].used == 0) best = index;
    }
    if (best != EXPLOREBOOK_NO_INDEX) return best;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_TARGETS; index++) {
        const explorebook_target_row *row = &book->targets[index];
        if (best != EXPLOREBOOK_NO_INDEX && row->target > book->targets[best].target) continue;
        if (!target_in_use(book, row)) best = index;
    }
    return best;
}

uint32_t explorebook_version_slot(const explorebook_book *book, uint64_t version) {
    uint32_t best = explorebook_version_index(book, version);
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS && best == EXPLOREBOOK_NO_INDEX; index++) {
        if (book->versions[index].used == 0) best = index;
    }
    if (best != EXPLOREBOOK_NO_INDEX) return best;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS; index++) {
        const explorebook_version_row *row = &book->versions[index];
        if (best != EXPLOREBOOK_NO_INDEX && row->version > book->versions[best].version) continue;
        if (!version_in_use(book, row)) best = index;
    }
    return best;
}

static void forget_versions_of(explorebook_book *book, uint32_t target) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS; index++) {
        if (book->versions[index].target == target) memset(&book->versions[index], 0, sizeof book->versions[index]);
    }
}

uint32_t explorebook_alloc_target(explorebook_book *book, uint32_t target) {
    uint32_t slot = explorebook_target_slot(book, target);
    if (slot == EXPLOREBOOK_NO_INDEX) return slot;
    explorebook_target_row *row = &book->targets[slot];
    if (row->used != 0 && row->target == target) return slot;
    if (row->used != 0) forget_versions_of(book, row->target);
    memset(book->coverage[slot], 0, sizeof book->coverage[slot]);
    memset(row, 0, sizeof *row);
    row->used = 1;
    row->target = target;
    return slot;
}

uint32_t explorebook_alloc_version(explorebook_book *book, uint64_t version) {
    uint32_t slot = explorebook_version_slot(book, version);
    if (slot == EXPLOREBOOK_NO_INDEX) return slot;
    explorebook_version_row *row = &book->versions[slot];
    if (row->used != 0 && row->version == version) return slot;
    memset(row, 0, sizeof *row);
    row->used = 1;
    row->version = version;
    return slot;
}

uint32_t explorebook_alloc_rule(explorebook_book *book, const explorebook_rule_ref *ref) {
    uint32_t found = explorebook_rule_index(book, ref);
    if (found != EXPLOREBOOK_NO_INDEX) return found;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_RULES; index++) {
        if (book->rules[index].used == 0) {
            explorebook_rule_row *row = &book->rules[index];
            memset(row, 0, sizeof *row);
            row->used = 1;
            row->rule_part = ref->rule_part;
            row->target = ref->rule_family == EXPLORE_FAMILY_APP ? ref->target : 0;
            row->rule_number = ref->rule_number;
            row->rule_family = ref->rule_family;
            row->state = EXPLORE_STATE_TRIAL;
            return index;
        }
    }
    return EXPLOREBOOK_NO_INDEX;
}

static uint32_t find_evictable_cause(const explorebook_book *book, bool allow_result) {
    uint32_t best = EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        const explorebook_cause_row *row = &book->causes[index];
        if (row->used == 0 || row->has_open != 0 || row->has_wait != 0) continue;
        if (!allow_result && (row->has_closed != 0 || row->has_checked != 0)) continue;
        if (best == EXPLOREBOOK_NO_INDEX || row->last_seen_seq < book->causes[best].last_seen_seq) best = index;
    }
    return best;
}

uint32_t explorebook_alloc_cause(explorebook_book *book, uint64_t cause, uint64_t seq) {
    uint32_t slot = explorebook_cause_index(book, cause);
    if (slot != EXPLOREBOOK_NO_INDEX) return slot;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        if (book->causes[index].used == 0) {
            slot = index;
            break;
        }
    }
    if (slot == EXPLOREBOOK_NO_INDEX) slot = find_evictable_cause(book, false);
    if (slot == EXPLOREBOOK_NO_INDEX) slot = find_evictable_cause(book, true);
    if (slot == EXPLOREBOOK_NO_INDEX) return EXPLOREBOOK_NO_INDEX;
    memset(&book->causes[slot], 0, sizeof book->causes[slot]);
    book->causes[slot].used = 1;
    book->causes[slot].cause = cause;
    book->causes[slot].last_seen_seq = seq;
    book->causes[slot].rule_index = EXPLOREBOOK_NO_INDEX;
    return slot;
}

uint32_t explorebook_alloc_case(explorebook_book *book) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CASES; index++) {
        if (book->cases[index].used == 0) return index;
    }
    return EXPLOREBOOK_NO_INDEX;
}

static uint32_t find_paused_wait(const explorebook_book *book) {
    uint32_t best = EXPLOREBOOK_NO_INDEX;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) {
        const explorebook_wait_row *row = &book->waits[index];
        if (row->used == 0 || explorebook_target_is_on(book, row->target)) continue;
        if (best == EXPLOREBOOK_NO_INDEX || row->order_seq < book->waits[best].order_seq) best = index;
    }
    return best;
}

uint32_t explorebook_wait_slot(const explorebook_book *book, uint32_t target) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) {
        if (book->waits[index].used == 0) return index;
    }
    return explorebook_target_is_on(book, target) ? find_paused_wait(book) : EXPLOREBOOK_NO_INDEX;
}

void explorebook_drop_wait(explorebook_book *book, uint32_t wait_idx) {
    if (wait_idx >= EXPLOREBOOK_MAX_WAITS || book->waits[wait_idx].used == 0) return;
    uint32_t cause_idx = book->waits[wait_idx].cause_index;
    if (cause_idx < EXPLOREBOOK_MAX_CAUSES && book->causes[cause_idx].used != 0) {
        if (book->causes[cause_idx].cause == book->waits[wait_idx].cause) book->causes[cause_idx].has_wait = 0;
    }
    memset(&book->waits[wait_idx], 0, sizeof book->waits[wait_idx]);
}

void explorebook_drop_cause_wait(explorebook_book *book, uint64_t cause) {
    uint32_t wait_idx = explorebook_wait_index_by_cause(book, cause);
    if (wait_idx != EXPLOREBOOK_NO_INDEX) explorebook_drop_wait(book, wait_idx);
}

enum { COVERAGE_BITS = 4, COVERAGE_EVEN_RULE = 0x0F, COVERAGE_ODD_RULE = 0xF0 };

static uint8_t coverage_rank(uint8_t status) {
    static const uint8_t ranks[] = {[EXPLORE_RULE_NEVER_LOOKED] = 1, [EXPLORE_RULE_NOT_CHECKED] = 2,
                                    [EXPLORE_RULE_NOT_COUNTED] = 3, [EXPLORE_RULE_LOOKED] = 4};
    return status < sizeof ranks ? ranks[status] : 0;
}

uint8_t explorebook_get_coverage(const explorebook_book *book, uint32_t target_idx, uint32_t rule_idx) {
    if (target_idx >= EXPLOREBOOK_MAX_TARGETS || rule_idx >= EXPLOREBOOK_MAX_RULES) return 0;
    uint8_t byte = book->coverage[target_idx][rule_idx >> 1];
    if ((rule_idx & 1u) == 0) return byte & COVERAGE_EVEN_RULE;
    return byte >> COVERAGE_BITS;
}

void explorebook_set_coverage(explorebook_book *book, uint32_t target_idx, uint32_t rule_idx, uint8_t status) {
    static const uint8_t high_nibbles[5] = {0x00u, 0x10u, 0x20u, 0x30u, 0x40u};
    if (target_idx >= EXPLOREBOOK_MAX_TARGETS || rule_idx >= EXPLOREBOOK_MAX_RULES || status > EXPLORE_RULE_NOT_COUNTED) return;
    uint8_t current = explorebook_get_coverage(book, target_idx, rule_idx);
    if (coverage_rank(status) < coverage_rank(current)) return;
    uint8_t *slot = &book->coverage[target_idx][rule_idx >> 1];
    if ((rule_idx & 1u) == 0) {
        *slot &= COVERAGE_ODD_RULE;
        *slot |= status;
    } else {
        *slot &= COVERAGE_EVEN_RULE;
        *slot |= high_nibbles[status];
    }
}
