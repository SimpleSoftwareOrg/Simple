#include <string.h>

#include "systems/desk/work/evidence/src/evidence_internal.h"

static uint8_t evidence_default_step_class(const work_step *step) {
    if ((step->flags & WORK_STEP_FLAG_LANDMARK) != 0u) return WORK_RETENTION_SHORT;
    if (step->question_code == WORK_QID_SESSION_ALIVE) return WORK_RETENTION_SHORT;
    return WORK_RETENTION_KEEP;
}

static void evidence_fill_default_classes(evidence_playbook *book, const unsigned char *tail, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        work_step step;
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        book->step_classes[index] = evidence_default_step_class(&step);
    }
}

void evidence_state_on_playbook(evidence_state *state, const ev_head *head,
                                const work_playbook_loaded *event, ev_bytes tail) {
    evidence_playbook *book;
    (void)head;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return;
    if (tail.bytes == NULL || tail.len != (uint32_t)event->step_count * WORK_STEP_BYTES) return;
    book = evidence_alloc_playbook(state, event->playbook_hash);
    if (book == NULL) return;
    if (book->version == 0u) {
        state->next_playbook_version = evidence_add_u32_sat(state->next_playbook_version, 1u);
        book->version = state->next_playbook_version;
    }
    book->step_count = event->step_count;
    if (book->has_classes == 0u) evidence_fill_default_classes(book, tail.bytes, event->step_count);
}

void evidence_state_on_step_classes(evidence_state *state, const ev_head *head,
                                    const work_step_classes_set *event, ev_bytes tail) {
    evidence_playbook *book;
    (void)head;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return;
    if (tail.bytes == NULL || tail.len != (uint32_t)event->step_count * WORK_STEP_CLASS_BYTES) return;
    for (uint16_t index = 0; index < event->step_count; index++) {
        if (!evidence_valid_class(tail.bytes[index])) return;
    }
    book = evidence_alloc_playbook(state, event->playbook_hash);
    if (book == NULL) return;
    book->step_count = event->step_count;
    book->has_classes = 1u;
    for (uint16_t index = 0; index < event->step_count; index++) {
        book->step_classes[index] = tail.bytes[index];
    }
}

void evidence_state_on_retention(evidence_state *state, const ev_head *head, const work_retention_set *event) {
    (void)head;
    if (event->short_span_s < WORK_SHORT_SPAN_MIN_S || event->short_span_s > WORK_SHORT_SPAN_MAX_S) return;
    if (event->keep_span_s < WORK_KEEP_SPAN_MIN_S || event->keep_span_s > WORK_KEEP_SPAN_MAX_S) return;
    if (event->short_span_s > event->keep_span_s) return;
    state->short_span_s = event->short_span_s;
    state->keep_span_s = event->keep_span_s;
}

static void evidence_deactivate_others(evidence_state *state, uint32_t active_run_id) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_RUNS; index++) {
        if (state->runs[index].used != 0u && state->runs[index].run_id != active_run_id) {
            state->runs[index].active = 0u;
        }
    }
}

void evidence_state_on_run_started(evidence_state *state, const ev_head *head, const work_run_started *event) {
    evidence_run *run = evidence_alloc_run(state, event->run_id);
    const evidence_playbook *book;
    if (run == NULL) {
        evidence_deactivate_others(state, UINT32_MAX);
        state->has_active_run = 0u;
        return;
    }
    evidence_deactivate_others(state, event->run_id);
    memcpy(run->playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    memcpy(run->approval_hash, event->content_hash, WORK_HASH_BYTES);
    book = evidence_find_playbook_const(state, event->playbook_hash);
    if (book != NULL) run->playbook_version = book->version;
    run->has_approval = 1u;
    run->active = 1u;
    evidence_touch_run_seq(run, head->seq);
    state->active_run_id = event->run_id;
    state->has_active_run = 1u;
    state->current_step_index = 0u;
}

void evidence_state_on_step_started(evidence_state *state, const ev_head *head, const work_step_started *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    if (event->step_index <= WORK_STEP_INDEX_MAX) state->current_step_index = event->step_index;
    if (run != NULL) evidence_touch_run_seq(run, head->seq);
}

void evidence_state_on_step_ended(evidence_state *state, const ev_head *head, const work_step_ended *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    if (run != NULL) evidence_touch_run_seq(run, head->seq);
}

static evidence_exchange *evidence_find_pending_exchange(evidence_state *state, uint32_t run_id,
                                                         uint16_t step_index,
                                                         const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0; index < EVIDENCE_MAX_EXCHANGES; index++) {
        evidence_exchange *item = &state->exchanges[index];
        if (item->used != 0u && item->answered == 0u && item->run_id == run_id &&
            item->step_index == step_index && memcmp(item->frame_hash, hash, WORK_HASH_BYTES) == 0) {
            return item;
        }
    }
    return NULL;
}

void evidence_state_on_verify_asked(evidence_state *state, const ev_head *head, const work_verify_asked *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    evidence_exchange *item;
    if (event->run_id == WORK_LANDMARK_RUN_ID) return;
    if (run == NULL || event->step_index > WORK_STEP_INDEX_MAX) return;
    evidence_touch_run_seq(run, head->seq);
    item = evidence_alloc_exchange(state);
    if (item == NULL) return;
    memcpy(item->frame_hash, event->frame_hash, WORK_HASH_BYTES);
    item->order_seq = head->seq;
    item->run_id = event->run_id;
    item->step_index = event->step_index;
    item->question_code = event->question_code;
    item->answered = 0u;
    run->exchange_count = evidence_add_u32_sat(run->exchange_count, 1u);
}

static evidence_exchange *evidence_get_or_add_exchange(evidence_state *state, evidence_run *run,
                                                        const uint8_t hash[WORK_HASH_BYTES], uint16_t step_index) {
    evidence_exchange *item = evidence_find_pending_exchange(state, run->run_id, step_index, hash);
    if (item != NULL) return item;
    item = evidence_alloc_exchange(state);
    if (item == NULL) return NULL;
    memcpy(item->frame_hash, hash, WORK_HASH_BYTES);
    item->run_id = run->run_id;
    item->step_index = step_index;
    run->exchange_count = evidence_add_u32_sat(run->exchange_count, 1u);
    return item;
}

void evidence_state_on_verify_answered(evidence_state *state, const ev_head *head,
                                       const work_verify_answered *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    evidence_exchange *item;
    if (event->run_id == WORK_LANDMARK_RUN_ID) return;
    if (run == NULL || event->step_index > WORK_STEP_INDEX_MAX) return;
    evidence_touch_run_seq(run, head->seq);
    item = evidence_get_or_add_exchange(state, run, event->frame_hash, event->step_index);
    if (item == NULL) return;
    if (item->order_seq == 0u) item->order_seq = head->seq;
    item->question_code = event->question_code;
    item->answer_code = event->answer_code;
    item->answered = 1u;
}

void evidence_state_on_verify_replied(evidence_state *state, const ev_head *head,
                                      const work_verify_replied *event) {
    work_verify_answered answered = {0};
    if (event->question_kind == WORK_QKIND_LANDMARK) return;
    memcpy(answered.frame_hash, event->frame_hash, sizeof answered.frame_hash);
    answered.run_id = event->run_id;
    answered.step_index = event->step_index;
    answered.question_code = event->question_code;
    answered.answer_code = event->answer_code;
    evidence_state_on_verify_answered(state, head, &answered);
}

void evidence_state_on_readback_started(evidence_state *state, const ev_head *head,
                                        const work_readback_started *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    if (run == NULL) return;
    evidence_touch_run_seq(run, head->seq);
    state->active_rb_run_id = event->run_id;
    state->has_active_rb = 1u;
}

void evidence_state_on_readback_ended(evidence_state *state, const ev_head *head, const work_readback_ended *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    if (run != NULL) evidence_touch_run_seq(run, head->seq);
    if (state->has_active_rb != 0u && state->active_rb_run_id == event->run_id) {
        state->has_active_rb = 0u;
    }
}

void evidence_state_on_verify_usage(evidence_state *state, const ev_head *head, const work_verify_usage *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    evidence_exchange *item;
    if (run == NULL || event->step_index > WORK_STEP_INDEX_MAX) return;
    evidence_touch_run_seq(run, head->seq);
    item = evidence_get_or_add_exchange(state, run, event->frame_hash, event->step_index);
    if (item == NULL) return;
    if (item->order_seq == 0u) item->order_seq = head->seq;
    item->question_code = event->question_code;
    item->answer_code = event->answer_code;
    item->answered = 1u;
    item->tokens_in = evidence_add_u64_sat(item->tokens_in, event->tokens_in);
    item->tokens_out = evidence_add_u64_sat(item->tokens_out, event->tokens_out);
    run->tokens_in = evidence_add_u64_sat(run->tokens_in, event->tokens_in);
    run->tokens_out = evidence_add_u64_sat(run->tokens_out, event->tokens_out);
}

void evidence_state_on_run_ended(evidence_state *state, const ev_head *head, const work_run_ended *event) {
    evidence_run *run = evidence_find_run(state, event->run_id);
    if (run != NULL) {
        run->active = 0u;
        evidence_touch_run_seq(run, head->seq);
    }
    if (state->has_active_run != 0u && state->active_run_id == event->run_id) {
        state->has_active_run = 0u;
    }
}

void evidence_state_on_frame_removed(evidence_state *state, const ev_head *head, const work_frame_removed *event) {
    (void)head;
    if (event->step_index > WORK_STEP_INDEX_MAX) return;
    if (!evidence_valid_class(event->retention_class)) return;
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES; index++) {
        evidence_frame *frame = &state->frames[index];
        if (frame->used == 0u || frame->removed != 0u) continue;
        if (frame->run_id != event->run_id || frame->step_index != event->step_index) continue;
        if (memcmp(frame->frame_hash, event->frame_hash, WORK_HASH_BYTES) != 0) continue;
        frame->removed = 1u;
        frame->removed_time_us = event->removed_time_us;
        return;
    }
}

void evidence_state_on_tick(evidence_state *state, const ev_head *head, const work_tick *event) {
    (void)event;
    state->last_tick_time_us = head->time_us;
    state->has_tick_time = 1u;
}

static uint8_t evidence_frame_class(const evidence_state *state, const evidence_run *run,
                                    uint16_t step_index, uint8_t short_lived) {
    const evidence_playbook *book = evidence_find_playbook_const(state, run->playbook_hash);
    if (book != NULL && book->has_classes != 0u && step_index < book->step_count) {
        if (evidence_valid_class(book->step_classes[step_index])) return book->step_classes[step_index];
    }
    if (book != NULL && step_index < book->step_count) {
        if (book->step_classes[step_index] == WORK_RETENTION_SHORT) return WORK_RETENTION_SHORT;
    }
    return short_lived != 0u ? WORK_RETENTION_SHORT : WORK_RETENTION_KEEP;
}

static bool evidence_pick_frame_step(const evidence_state *state, uint32_t step_num, uint16_t *out_step) {
    if (step_num <= WORK_STEP_INDEX_MAX) {
        uint16_t narrowed = 0;
        memcpy(&narrowed, &step_num, sizeof narrowed);
        *out_step = narrowed;
        return true;
    }
    if (state->current_step_index <= WORK_STEP_INDEX_MAX) {
        *out_step = state->current_step_index;
        return true;
    }
    return false;
}

static void evidence_write_frame(evidence_state *state, evidence_run *run, const ev_head *head,
                                 const guest_screen_frame *event) {
    uint16_t step_index;
    evidence_frame *frame;
    if (!evidence_pick_frame_step(state, event->step_num, &step_index)) return;
    frame = evidence_alloc_frame(state);
    if (frame == NULL) return;
    memcpy(frame->frame_hash, event->hash, WORK_HASH_BYTES);
    frame->captured_time_us = head->time_us;
    frame->order_seq = head->seq;
    frame->run_id = run->run_id;
    frame->step_index = step_index;
    frame->retention_class = evidence_frame_class(state, run, step_index, event->short_lived);
    run->frame_count = evidence_add_u32_sat(run->frame_count, 1u);
    evidence_touch_run_seq(run, head->seq);
}

void evidence_state_on_screen_frame(evidence_state *state, const ev_head *head, const guest_screen_frame *event) {
    evidence_run *run;
    uint32_t target_id;
    if (event->step_num == (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return;
    if (state->has_active_run == 0u && state->has_active_rb == 0u) return;
    target_id = state->has_active_run != 0u ? state->active_run_id : state->active_rb_run_id;
    run = evidence_find_run(state, target_id);
    if (run == NULL) return;
    evidence_write_frame(state, run, head, event);
}
