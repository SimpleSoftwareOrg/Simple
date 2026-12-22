#include <string.h>

#include "systems/desk/work/evidence/src/evidence_internal.h"

uint64_t evidence_add_u64_sat(uint64_t base, uint64_t delta) {
    if (UINT64_MAX - base < delta) return UINT64_MAX;
    return base + delta;
}

uint32_t evidence_add_u32_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

bool evidence_is_older(int64_t now_us, int64_t captured_us, uint32_t span_s) {
    uint64_t span_us;
    uint64_t elapsed;
    if (now_us <= captured_us) return false;
    span_us = (uint64_t)span_s * (uint64_t)EVIDENCE_USEC_PER_SEC;
    elapsed = (uint64_t)now_us - (uint64_t)captured_us;
    return elapsed > span_us;
}

bool evidence_valid_class(uint8_t retention_class) {
    return retention_class == WORK_RETENTION_KEEP || retention_class == WORK_RETENTION_SHORT;
}

uint32_t evidence_effective_short_span(const evidence_state *state) {
    uint32_t span = state->short_span_s;
    if (span < WORK_SHORT_SPAN_MIN_S || span > WORK_SHORT_SPAN_MAX_S) return WORK_SHORT_SPAN_DEFAULT_S;
    return span;
}

uint32_t evidence_effective_keep_span(const evidence_state *state) {
    uint32_t span = state->keep_span_s;
    if (span < WORK_KEEP_SPAN_MIN_S || span > WORK_KEEP_SPAN_MAX_S) return WORK_KEEP_SPAN_DEFAULT_S;
    return span;
}

evidence_playbook *evidence_find_playbook(evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_PLAYBOOKS; index++) {
        if (state->playbooks[index].used != 0u &&
            memcmp(state->playbooks[index].playbook_hash, hash, WORK_HASH_BYTES) == 0) {
            return &state->playbooks[index];
        }
    }
    return NULL;
}

const evidence_playbook *evidence_find_playbook_const(const evidence_state *state,
                                                      const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_PLAYBOOKS; index++) {
        if (state->playbooks[index].used != 0u &&
            memcmp(state->playbooks[index].playbook_hash, hash, WORK_HASH_BYTES) == 0) {
            return &state->playbooks[index];
        }
    }
    return NULL;
}

evidence_playbook *evidence_alloc_playbook(evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]) {
    evidence_playbook *found = evidence_find_playbook(state, hash);
    if (found != NULL) return found;
    for (uint32_t index = 0; index < EVIDENCE_MAX_PLAYBOOKS; index++) {
        if (state->playbooks[index].used == 0u) {
            memset(&state->playbooks[index], 0, sizeof state->playbooks[index]);
            memcpy(state->playbooks[index].playbook_hash, hash, WORK_HASH_BYTES);
            state->playbooks[index].used = 1u;
            state->playbook_count = evidence_add_u32_sat(state->playbook_count, 1u);
            return &state->playbooks[index];
        }
    }
    return NULL;
}

evidence_run *evidence_find_run(evidence_state *state, uint32_t run_id) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_RUNS; index++) {
        if (state->runs[index].used != 0u && state->runs[index].run_id == run_id) {
            return &state->runs[index];
        }
    }
    return NULL;
}

const evidence_run *evidence_find_run_const(const evidence_state *state, uint32_t run_id) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_RUNS; index++) {
        if (state->runs[index].used != 0u && state->runs[index].run_id == run_id) {
            return &state->runs[index];
        }
    }
    return NULL;
}

static bool evidence_run_short_removed(const evidence_state *state, uint32_t run_id) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        const evidence_frame *frame = &state->frames[index];
        if (frame->used != 0u && frame->run_id == run_id &&
            frame->retention_class == WORK_RETENTION_SHORT && frame->removed == 0u) {
            return false;
        }
    }
    return true;
}

static uint32_t evidence_count_run_frames(const evidence_state *state, uint32_t run_id) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        if (state->frames[index].used != 0u && state->frames[index].run_id == run_id) total += 1u;
    }
    return total;
}

static uint32_t evidence_count_run_exchanges(const evidence_state *state, uint32_t run_id) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < EVIDENCE_MAX_EXCHANGES; index++) {
        if (state->exchanges[index].used != 0u && state->exchanges[index].run_id == run_id) total += 1u;
    }
    return total;
}

static bool evidence_run_matches_need(const evidence_state *state, uint32_t run_id,
                                      bool need_frame, bool need_exchange) {
    if (need_frame && evidence_count_run_frames(state, run_id) == 0u) return false;
    if (need_exchange && evidence_count_run_exchanges(state, run_id) == 0u) return false;
    return evidence_run_short_removed(state, run_id);
}

static void evidence_clear_run_items(evidence_state *state, uint32_t run_id) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        if (state->frames[index].used != 0u && state->frames[index].run_id == run_id) {
            memset(&state->frames[index], 0, sizeof state->frames[index]);
            if (state->frame_count > 0u) state->frame_count -= 1u;
        }
    }
    for (uint32_t index = 0; index < EVIDENCE_MAX_EXCHANGES; index++) {
        if (state->exchanges[index].used != 0u && state->exchanges[index].run_id == run_id) {
            memset(&state->exchanges[index], 0, sizeof state->exchanges[index]);
            if (state->exchange_count > 0u) state->exchange_count -= 1u;
        }
    }
}

static bool evidence_run_is_evictable(const evidence_state *state, const evidence_run *run,
                                      bool need_frame, bool need_exchange) {
    if (run->used == 0u || run->active != 0u) return false;
    if (state->has_active_rb != 0u && run->run_id == state->active_rb_run_id) return false;
    return evidence_run_matches_need(state, run->run_id, need_frame, need_exchange);
}

bool evidence_evict_one_run(evidence_state *state, bool need_frame, bool need_exchange) {
    uint32_t chosen = EVIDENCE_MAX_RUNS;
    uint32_t best_order = UINT32_MAX;
    for (uint32_t index = 0; index < EVIDENCE_MAX_RUNS; index++) {
        const evidence_run *run = &state->runs[index];
        if (!evidence_run_is_evictable(state, run, need_frame, need_exchange)) continue;
        if (chosen == EVIDENCE_MAX_RUNS || run->order_rank < best_order) {
            chosen = index;
            best_order = run->order_rank;
        }
    }
    if (chosen == EVIDENCE_MAX_RUNS) return false;
    evidence_clear_run_items(state, state->runs[chosen].run_id);
    memset(&state->runs[chosen], 0, sizeof state->runs[chosen]);
    if (state->run_count > 0u) state->run_count -= 1u;
    return true;
}

static evidence_run *evidence_free_run_slot(evidence_state *state) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_RUNS; index++) {
        if (state->runs[index].used == 0u) return &state->runs[index];
    }
    return NULL;
}

evidence_run *evidence_alloc_run(evidence_state *state, uint32_t run_id) {
    evidence_run *slot = evidence_find_run(state, run_id);
    if (slot != NULL) return slot;
    slot = evidence_free_run_slot(state);
    if (slot == NULL) {
        if (!evidence_evict_one_run(state, false, false)) return NULL;
        slot = evidence_free_run_slot(state);
    }
    if (slot == NULL) return NULL;
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    slot->run_id = run_id;
    state->next_run_order = evidence_add_u32_sat(state->next_run_order, 1u);
    slot->order_rank = state->next_run_order;
    state->run_count = evidence_add_u32_sat(state->run_count, 1u);
    return slot;
}

static evidence_frame *evidence_free_frame_slot(evidence_state *state) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        if (state->frames[index].used == 0u) return &state->frames[index];
    }
    return NULL;
}

evidence_frame *evidence_alloc_frame(evidence_state *state) {
    evidence_frame *slot = evidence_free_frame_slot(state);
    if (slot == NULL) {
        if (!evidence_evict_one_run(state, true, false)) return NULL;
        slot = evidence_free_frame_slot(state);
    }
    if (slot == NULL) return NULL;
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    state->frame_count = evidence_add_u32_sat(state->frame_count, 1u);
    return slot;
}

static evidence_exchange *evidence_free_exchange_slot(evidence_state *state) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_EXCHANGES; index++) {
        if (state->exchanges[index].used == 0u) return &state->exchanges[index];
    }
    return NULL;
}

evidence_exchange *evidence_alloc_exchange(evidence_state *state, const evidence_run *target) {
    evidence_exchange *slot = evidence_free_exchange_slot(state);
    if (slot == NULL) {
        if (!evidence_evict_one_run(state, false, true)) return NULL;
        if (target->used == 0u) return NULL;
        slot = evidence_free_exchange_slot(state);
    }
    if (slot == NULL) return NULL;
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    state->exchange_count = evidence_add_u32_sat(state->exchange_count, 1u);
    return slot;
}

void evidence_touch_run_seq(evidence_run *run, uint64_t seq) {
    if (run->first_seq == 0u || seq < run->first_seq) run->first_seq = seq;
    if (seq > run->last_seq) run->last_seq = seq;
}
