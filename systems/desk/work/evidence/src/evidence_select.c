#include <string.h>

#include "systems/desk/work/evidence/src/evidence_internal.h"

typedef struct evidence_cursor {
    uint64_t last_seq;
    uint32_t last_tie;
    uint8_t started;
    uint8_t reserved[3];
} evidence_cursor;

typedef struct evidence_pick {
    uint64_t seq;
    uint32_t tie;
    uint32_t index;
    uint8_t kind;
    uint8_t found;
    uint8_t reserved[2];
} evidence_pick;

uint32_t evidence_pack_step_classes(const work_step_classes_set *header, const uint8_t *classes,
                                    unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    if (header == NULL || classes == NULL || buffer == NULL) return 0u;
    if (header->step_count == 0u || header->step_count > WORK_STEPS_MAX) return 0u;
    tail_bytes = (uint32_t)header->step_count * WORK_STEP_CLASS_BYTES;
    if (buffer_bytes < WORK_STEP_CLASSES_SET_BYTES + tail_bytes) return 0u;
    memcpy(buffer, header, WORK_STEP_CLASSES_SET_BYTES);
    memcpy(buffer + WORK_STEP_CLASSES_SET_BYTES, classes, tail_bytes);
    return WORK_STEP_CLASSES_SET_BYTES + tail_bytes;
}

bool evidence_get_run(const evidence_state *state, uint32_t run_id, evidence_run_info *info) {
    const evidence_run *run;
    if (state == NULL || info == NULL) return false;
    run = evidence_find_run_const(state, run_id);
    if (run == NULL) return false;
    memset(info, 0, sizeof *info);
    memcpy(info->playbook_hash, run->playbook_hash, WORK_HASH_BYTES);
    memcpy(info->approval_hash, run->approval_hash, WORK_HASH_BYTES);
    info->first_seq = run->first_seq;
    info->last_seq = run->last_seq;
    info->tokens_in = run->tokens_in;
    info->tokens_out = run->tokens_out;
    info->run_id = run->run_id;
    info->playbook_version = run->playbook_version;
    info->frame_count = run->frame_count;
    info->exchange_count = run->exchange_count;
    info->active = run->active;
    info->has_approval = run->has_approval;
    return true;
}

static bool evidence_after_cursor(const evidence_cursor *cursor, uint64_t seq, uint32_t tie) {
    if (cursor->started == 0u) return true;
    if (seq > cursor->last_seq) return true;
    return seq == cursor->last_seq && tie > cursor->last_tie;
}

static bool evidence_before_pick(const evidence_pick *best, uint64_t seq, uint32_t tie) {
    if (best->found == 0u) return true;
    if (seq < best->seq) return true;
    return seq == best->seq && tie < best->tie;
}

static void evidence_scan_frames(const evidence_state *state, uint32_t run_id,
                                 const evidence_cursor *cursor, evidence_pick *best) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        const evidence_frame *frame = &state->frames[index];
        if (frame->used == 0u || frame->run_id != run_id) continue;
        if (!evidence_after_cursor(cursor, frame->order_seq, index)) continue;
        if (!evidence_before_pick(best, frame->order_seq, index)) continue;
        best->seq = frame->order_seq;
        best->tie = index;
        best->index = index;
        best->kind = EVIDENCE_ITEM_FRAME;
        best->found = 1u;
    }
}

static void evidence_scan_exchanges(const evidence_state *state, uint32_t run_id,
                                    const evidence_cursor *cursor, evidence_pick *best) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_EXCHANGES; index++) {
        const evidence_exchange *item = &state->exchanges[index];
        uint32_t tie = EVIDENCE_MAX_FRAMES + index;
        if (item->used == 0u || item->run_id != run_id) continue;
        if (!evidence_after_cursor(cursor, item->order_seq, tie)) continue;
        if (!evidence_before_pick(best, item->order_seq, tie)) continue;
        best->seq = item->order_seq;
        best->tie = tie;
        best->index = index;
        best->kind = EVIDENCE_ITEM_VERIFY;
        best->found = 1u;
    }
}

static void evidence_fill_frame_item(const evidence_frame *frame, evidence_item *dest) {
    memcpy(dest->hash, frame->frame_hash, WORK_HASH_BYTES);
    dest->order_seq = frame->order_seq;
    dest->time_us = frame->captured_time_us;
    dest->removed_time_us = frame->removed_time_us;
    dest->step_index = frame->step_index;
    dest->kind = EVIDENCE_ITEM_FRAME;
    dest->retention_class = frame->retention_class;
    dest->removed = frame->removed;
}

static void evidence_fill_verify_item(const evidence_exchange *item, evidence_item *dest) {
    memcpy(dest->hash, item->frame_hash, WORK_HASH_BYTES);
    dest->order_seq = item->order_seq;
    dest->tokens_in = item->tokens_in;
    dest->tokens_out = item->tokens_out;
    dest->step_index = item->step_index;
    dest->kind = EVIDENCE_ITEM_VERIFY;
    dest->question_code = item->question_code;
    dest->answer_code = item->answer_code;
}

static void evidence_fill_item(const evidence_state *state, const evidence_pick *pick, evidence_item *dest) {
    memset(dest, 0, sizeof *dest);
    if (pick->kind == EVIDENCE_ITEM_FRAME) {
        evidence_fill_frame_item(&state->frames[pick->index], dest);
        return;
    }
    evidence_fill_verify_item(&state->exchanges[pick->index], dest);
}

uint32_t evidence_list_run(const evidence_state *state, uint32_t run_id,
                           evidence_item *items, uint32_t items_cap) {
    evidence_cursor cursor = {0};
    uint32_t total = 0;
    if (state == NULL) return 0u;
    for (;;) {
        evidence_pick best = {0};
        evidence_scan_frames(state, run_id, &cursor, &best);
        evidence_scan_exchanges(state, run_id, &cursor, &best);
        if (best.found == 0u) break;
        if (items != NULL && total < items_cap) evidence_fill_item(state, &best, &items[total]);
        cursor.last_seq = best.seq;
        cursor.last_tie = best.tie;
        cursor.started = 1u;
        total += 1u;
    }
    return total;
}

bool evidence_newest_frame(const evidence_state *state, uint32_t run_id, uint8_t hash[WORK_HASH_BYTES]) {
    const evidence_frame *newest = NULL;
    if (state == NULL || hash == NULL) return false;
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        const evidence_frame *frame = &state->frames[index];
        if (frame->used == 0u || frame->run_id != run_id) continue;
        if (newest == NULL || frame->order_seq >= newest->order_seq) newest = frame;
    }
    if (newest == NULL) return false;
    memcpy(hash, newest->frame_hash, WORK_HASH_BYTES);
    return true;
}

static void evidence_record_fate(evidence_fate *fate, const evidence_frame *frame) {
    if (frame->removed == 0u) {
        fate->status = EVIDENCE_FATE_PRESENT;
        fate->retention_class = frame->retention_class;
        fate->removed_time_us = 0;
        fate->run_id = frame->run_id;
        fate->step_index = frame->step_index;
        return;
    }
    if (fate->status == EVIDENCE_FATE_UNKNOWN || frame->removed_time_us >= fate->removed_time_us) {
        fate->status = EVIDENCE_FATE_REMOVED;
        fate->retention_class = frame->retention_class;
        fate->removed_time_us = frame->removed_time_us;
        fate->run_id = frame->run_id;
        fate->step_index = frame->step_index;
    }
}

evidence_fate evidence_hash_fate(const evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]) {
    evidence_fate fate = {0};
    if (state == NULL || hash == NULL) return fate;
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        const evidence_frame *frame = &state->frames[index];
        if (frame->used == 0u || memcmp(frame->frame_hash, hash, WORK_HASH_BYTES) != 0) continue;
        evidence_record_fate(&fate, frame);
        if (fate.status == EVIDENCE_FATE_PRESENT) return fate;
    }
    return fate;
}

bool evidence_run_tokens(const evidence_state *state, uint32_t run_id, uint64_t *tokens_in, uint64_t *tokens_out) {
    const evidence_run *run;
    if (state == NULL || tokens_in == NULL || tokens_out == NULL) return false;
    run = evidence_find_run_const(state, run_id);
    if (run == NULL) return false;
    *tokens_in = run->tokens_in;
    *tokens_out = run->tokens_out;
    return true;
}

uint32_t evidence_run_count(const evidence_state *state) {
    return state == NULL ? 0u : state->run_count;
}

uint32_t evidence_frame_count(const evidence_state *state) {
    return state == NULL ? 0u : state->frame_count;
}

uint32_t evidence_exchange_count(const evidence_state *state) {
    return state == NULL ? 0u : state->exchange_count;
}

uint32_t evidence_short_span_s(const evidence_state *state) {
    return state == NULL ? WORK_SHORT_SPAN_DEFAULT_S : evidence_effective_short_span(state);
}

uint32_t evidence_keep_span_s(const evidence_state *state) {
    return state == NULL ? WORK_KEEP_SPAN_DEFAULT_S : evidence_effective_keep_span(state);
}
