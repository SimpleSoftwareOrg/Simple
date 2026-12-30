#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

enum { SEEN_BELOW_TIERS = 0, SEEN_FIRST_TIER, SEEN_SECOND_TIER, SEEN_THIRD_TIER };

uint32_t explorebook_sat_add_u32(uint32_t base, uint32_t add) {
    return UINT32_MAX - base < add ? UINT32_MAX : base + add;
}

uint64_t explorebook_sat_add_u64(uint64_t base, uint64_t add) {
    return UINT64_MAX - base < add ? UINT64_MAX : base + add;
}

uint8_t explorebook_seen_tier_of(uint32_t count) {
    if (count >= EXPLOREBOOK_SEEN_THIRD) return SEEN_THIRD_TIER;
    if (count >= EXPLOREBOOK_SEEN_SECOND) return SEEN_SECOND_TIER;
    if (count >= EXPLOREBOOK_SEEN_FIRST) return SEEN_FIRST_TIER;
    return SEEN_BELOW_TIERS;
}

bool explorebook_day_passed(int64_t now_us, int64_t start_us) {
    uint64_t day_us = (uint64_t)EXPLOREBOOK_DAY_S * (uint64_t)EXPLOREBOOK_MICROS_PER_S;
    if (now_us == INT64_MIN || start_us == INT64_MIN) return false;
    if (now_us <= start_us) return false;
    return (uint64_t)now_us - (uint64_t)start_us >= day_us;
}

static uint64_t trial_bit(uint32_t rule_idx) {
    return UINT64_C(1) << (rule_idx % EXPLOREBOOK_WORD_BITS);
}

static void found_on_live(explorebook_rule_row *rule, uint64_t find) {
    rule->found_on_live = 1;
    if (rule->found_on_live_find == 0) rule->found_on_live_find = find;
}

void explorebook_note_trial_find(explorebook_book *book, uint32_t rule_idx, uint32_t ver_idx, uint64_t find) {
    if (rule_idx >= EXPLOREBOOK_MAX_RULES || book->rules[rule_idx].state != EXPLORE_STATE_TRIAL) return;
    book->versions[ver_idx].trial_finds[rule_idx / EXPLOREBOOK_WORD_BITS] |= trial_bit(rule_idx);
    book->rules[rule_idx].trial_find = find;
    if (book->versions[ver_idx].live != 0) found_on_live(&book->rules[rule_idx], find);
}

static uint64_t find_of_rule(const explorebook_book *book, uint32_t rule_idx, uint64_t version) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        const explorebook_cause_row *cause = &book->causes[index];
        if (cause->used == 0 || cause->rule_index != rule_idx || cause->last_find_version != version) continue;
        if (cause->last_find_seq != 0) return cause->last_find_seq;
    }
    return book->rules[rule_idx].trial_find;
}

void explorebook_mark_live_finds(explorebook_book *book, uint32_t ver_idx) {
    const explorebook_version_row *ver = &book->versions[ver_idx];
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_RULES; index++) {
        explorebook_rule_row *rule = &book->rules[index];
        if ((ver->trial_finds[index / EXPLOREBOOK_WORD_BITS] & trial_bit(index)) == 0 || rule->state != EXPLORE_STATE_TRIAL) continue;
        found_on_live(rule, find_of_rule(book, index, ver->version));
    }
}

void explorebook_restart_trial(explorebook_book *book, uint32_t rule_idx) {
    explorebook_rule_row *rule = &book->rules[rule_idx];
    rule->good_judged = 0;
    rule->found_on_live = 0;
    rule->found_on_live_find = 0;
    rule->trial_find = 0;
    rule->not_counted = 0;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_VERSIONS; index++) {
        book->versions[index].trial_finds[rule_idx / EXPLOREBOOK_WORD_BITS] &= ~trial_bit(rule_idx);
    }
}

void explorebook_clear_rule_quiet(explorebook_book *book, uint32_t rule_idx) {
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CAUSES; index++) {
        explorebook_cause_row *cause = &book->causes[index];
        if (cause->used == 0 || cause->rule_index != rule_idx) continue;
        if (cause->has_closed != 0 && cause->quiet == EXPLORE_QUIET_UNTIL_A_PERSON) {
            cause->has_closed = 0;
            cause->quiet = 0;
        }
    }
}

void explorebook_copy_find_to_cause(explorebook_cause_row *cause, const explorebook_wait_row *wait) {
    cause->target = wait->target;
    cause->rule_index = wait->rule_index;
    cause->last_find_seq = wait->find;
    cause->last_find_version = wait->version;
    cause->last_find_us = wait->find_us;
    cause->find_steps = wait->steps;
    cause->find_way = wait->way;
    cause->find_rule_bytes = wait->rule_bytes;
    memset(cause->find_rule, 0, sizeof cause->find_rule);
    if (wait->rule_bytes > 0 && wait->rule_bytes <= EXPLORE_RULE_MOST) {
        memcpy(cause->find_rule, wait->rule_text, wait->rule_bytes);
    }
}

void explorebook_store_checked(explorebook_cause_row *cause, uint64_t seq, const explore_checked *event) {
    cause->checked_seq = seq;
    memcpy(cause->checked_digest, event->list_digest, EXPLORE_DIGEST_BYTES);
    cause->checked_bytes = event->list_bytes;
    cause->checked_steps = event->steps;
    cause->checked_runs = event->runs;
    cause->checked_came_back = event->came_back;
    cause->checked_finished = event->finished;
    cause->has_checked = 1;
}
