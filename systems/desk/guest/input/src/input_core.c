#include <string.h>

#include "systems/desk/guest/input/src/input_glue.h"

static bool input_emit_refused(ev_out *out, uint16_t reason, uint16_t detail) {
    guest_input_refused event = {.reason = reason, .detail = detail};
    return input_emit_guest_input_refused(out, &event);
}

static void input_emit_move_step(const input_state *state, const input_click_plan *plan, uint32_t step_num,
                                 ev_out *out) {
    uint32_t pair[2] = {0, 0};
    guest_input_pointer_move move = {0};
    input_point_at(state, plan, step_num, pair);
    move.request_id = input_effective_next_req(state);
    move.pos_x = pair[0];
    move.pos_y = pair[1];
    move.delay_us = input_delay_in(input_effective_rng(state), INPUT_MOVE_DELAY_MIN_US, INPUT_MOVE_DELAY_MAX_US);
    (void)input_emit_pointer_move(out, &move);
}

static void input_emit_button_step(const input_state *state, uint8_t pressed, ev_out *out) {
    guest_input_button button = {0};
    button.request_id = input_effective_next_req(state);
    button.delay_us = input_delay_in(input_effective_rng(state), INPUT_BUTTON_DELAY_MIN_US, INPUT_BUTTON_DELAY_MAX_US);
    button.button = state->click.button;
    button.pressed = pressed;
    (void)input_emit_button(out, &button);
}

static void input_emit_key_step(const input_state *state, const input_key_step *step, ev_out *out) {
    guest_input_key key_event = {0};
    key_event.request_id = input_effective_next_req(state);
    key_event.delay_us = input_delay_in(input_effective_rng(state), INPUT_KEY_DELAY_MIN_US, INPUT_KEY_DELAY_MAX_US);
    key_event.key_code = step->key_code;
    key_event.pressed = step->pressed;
    (void)input_emit_key(out, &key_event);
}

void input_on_move_wanted(const ev_view *view, const ev_head *head, const guest_input_move_wanted *event,
                          ev_out *out) {
    const input_state *state = input_read_state(view);
    input_problem problem;
    input_click_plan plan = {0};
    if (state == NULL) return;
    problem = input_move_problem(state, head, event);
    if (problem.reason != 0) {
        (void)input_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    input_plan_move(state, event->pos_x, event->pos_y, &plan);
    input_emit_move_step(state, &plan, 1u, out);
}

void input_on_click_wanted(const ev_view *view, const ev_head *head, const guest_input_click_wanted *event,
                           ev_out *out) {
    const input_state *state = input_read_state(view);
    input_problem problem;
    input_click_plan plan = {0};
    if (state == NULL) return;
    problem = input_click_problem(state, head, event);
    if (problem.reason != 0) {
        (void)input_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    input_plan_click(state, event, &plan);
    input_emit_move_step(state, &plan, 1u, out);
}

static void input_emit_first_type_char(const input_state *state, const unsigned char *tail, uint32_t tail_bytes,
                                       ev_out *out) {
    uint32_t consumed = 0;
    uint32_t code_point = 0;
    input_key_step queue[INPUT_QUEUE_MAX];
    uint32_t queue_len = 0;
    if (!input_decode_utf8(tail, tail_bytes, &consumed, &code_point)) return;
    input_fill_codepoint(code_point, queue, &queue_len);
    if (queue_len > 0) input_emit_key_step(state, &queue[0], out);
}

void input_on_type_wanted(const ev_view *view, const ev_head *head, const guest_input_type_wanted *event,
                          ev_out *out) {
    const input_state *state = input_read_state(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    input_problem problem;
    if (state == NULL) return;
    if (event->text_bytes != tail_bytes) {
        (void)input_emit_refused(out, GUEST_REFUSE_BAD_TEXT, event->text_bytes);
        return;
    }
    problem = input_type_problem(state, head, tail, tail_bytes);
    if (problem.reason != 0) {
        (void)input_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    input_emit_first_type_char(state, tail, tail_bytes, out);
}

typedef struct input_blob_slice {
    const uint8_t *blob_hash;
    uint32_t offset;
    uint32_t length;
    uint32_t key_index;
} input_blob_slice;

static void input_emit_blob_key_step(const input_state *state, const input_blob_slice *slice, ev_out *out) {
    guest_input_blob_key event = {0};
    event.request_id = input_effective_next_req(state);
    memcpy(event.blob_hash, slice->blob_hash, EV_BLOB_HASH_BYTES);
    event.offset = slice->offset;
    event.length = slice->length;
    event.key_index = slice->key_index;
    event.delay_us = input_delay_in(input_effective_rng(state), INPUT_KEY_DELAY_MIN_US, INPUT_KEY_DELAY_MAX_US);
    (void)input_emit_blob_key(out, &event);
}

void input_on_blob_type_wanted(const ev_view *view, const ev_head *head, const guest_input_blob_type_wanted *event,
                               ev_out *out) {
    const input_state *state = input_read_state(view);
    input_problem problem;
    input_blob_slice slice;
    if (state == NULL) return;
    problem = input_blob_type_problem(state, head, event);
    if (problem.reason != 0) {
        (void)input_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    slice = (input_blob_slice){event->blob_hash, event->offset, event->length, 0u};
    input_emit_blob_key_step(state, &slice, out);
}

void input_on_key_wanted(const ev_view *view, const ev_head *head, const guest_input_key_wanted *event, ev_out *out) {
    const input_state *state = input_read_state(view);
    input_problem problem;
    input_key_step queue[INPUT_QUEUE_MAX];
    uint32_t queue_len = 0;
    if (state == NULL) return;
    problem = input_key_problem(state, head, event);
    if (problem.reason != 0) {
        (void)input_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    input_fill_key_chord(event, queue, &queue_len);
    if (queue_len > 0) input_emit_key_step(state, &queue[0], out);
}

static void input_continue_move(const input_state *state, ev_out *out) {
    if (state->phase == INPUT_PHASE_RUNNING && state->click.step_index < state->click.path_points &&
        state->click.path_points <= INPUT_PATH_MAX_POINTS) {
        input_emit_move_step(state, &state->click, state->click.step_index + 1u, out);
    }
}

static void input_continue_click(const input_state *state, ev_out *out) {
    if (state->phase == INPUT_PHASE_RUNNING && state->click.step_index < state->click.path_points &&
        state->click.path_points <= INPUT_PATH_MAX_POINTS) {
        input_emit_move_step(state, &state->click, state->click.step_index + 1u, out);
        return;
    }
    if (state->phase == INPUT_PHASE_PRESS) {
        input_emit_button_step(state, 1u, out);
        return;
    }
    if (state->phase == INPUT_PHASE_RELEASE) input_emit_button_step(state, 0u, out);
}

static void input_continue_blob_type(const input_state *state, ev_out *out) {
    if (state->phase == INPUT_PHASE_RUNNING && state->blob_key_index < state->blob_key_total) {
        input_blob_slice slice = {state->blob_hash, state->blob_offset, state->blob_length, state->blob_key_index};
        input_emit_blob_key_step(state, &slice, out);
    }
}

static void input_continue_active(const input_state *state, ev_out *out) {
    if (state->active_kind == INPUT_ACTIVE_MOVE) { input_continue_move(state, out); return; }
    if (state->active_kind == INPUT_ACTIVE_CLICK) { input_continue_click(state, out); return; }
    if (state->active_kind == INPUT_ACTIVE_BLOB_TYPE) { input_continue_blob_type(state, out); return; }
    if (state->phase == INPUT_PHASE_RUNNING && state->queue_pos < state->queue_len &&
        state->queue_len <= INPUT_QUEUE_MAX) {
        input_emit_key_step(state, &state->queue[state->queue_pos], out);
    }
}

void input_on_sent(const ev_view *view, const ev_head *head, const guest_input_sent *event, ev_out *out) {
    const input_state *state = input_read_state(view);
    (void)head;
    if (state == NULL || state->active_kind == INPUT_ACTIVE_IDLE) return;
    if (event->request_id != state->last_request_id) return;
    if (state->phase == INPUT_PHASE_WAIT_DONE) {
        guest_input_done done = {.request_id = event->request_id};
        (void)input_emit_input_done(out, &done);
        return;
    }
    input_continue_active(state, out);
}

void input_on_failed(const ev_view *view, const ev_head *head, const guest_input_failed *event, ev_out *out) {
    const input_state *state = input_read_state(view);
    uint16_t detail = input_detail_u16(event->error_code);
    (void)head;
    if (state == NULL || state->active_kind == INPUT_ACTIVE_IDLE) return;
    if (event->request_id != state->last_request_id) return;
    (void)input_emit_refused(out, GUEST_REFUSE_DRIVER, detail);
}

void input_on_run_started(const ev_view *view, const ev_head *head, const guest_input_run_started *event,
                          ev_out *out) {
    const input_state *state = input_read_state(view);
    input_problem problem;
    (void)event;
    if (state == NULL) return;
    problem = input_run_problem(state, head);
    if (problem.reason != 0) (void)input_emit_refused(out, problem.reason, problem.detail);
}

static void input_load_type_char(input_state *state) {
    uint32_t consumed = 0;
    uint32_t code_point = 0;
    if (state->text_bytes > GUEST_TEXT_MAX || state->text_pos >= state->text_bytes) {
        state->phase = INPUT_PHASE_WAIT_DONE;
        return;
    }
    if (!input_decode_utf8(state->text + state->text_pos, (uint32_t)(state->text_bytes - state->text_pos), &consumed,
                           &code_point)) {
        state->phase = INPUT_PHASE_WAIT_DONE;
        return;
    }
    state->text_char_len = consumed;
    state->queue_pos = 0;
    input_fill_codepoint(code_point, state->queue, &state->queue_len);
    if (state->queue_len == 0) state->phase = INPUT_PHASE_WAIT_DONE;
}

static void input_clear_active(input_state *state) {
    state->active_kind = INPUT_ACTIVE_IDLE;
    state->phase = INPUT_PHASE_RUNNING;
    state->queue_len = 0;
    state->queue_pos = 0;
    state->text_char_len = 0;
    state->text_bytes = 0;
    state->text_pos = 0;
    state->blob_offset = 0;
    state->blob_length = 0;
    state->blob_key_total = 0;
    state->blob_key_index = 0;
    memset(state->blob_hash, 0, sizeof state->blob_hash);
}

void input_state_on_move_wanted(input_state *state, const ev_head *head, const guest_input_move_wanted *event) {
    if (input_move_problem(state, head, event).reason != 0) return;
    input_apply_day(state, head->time_us);
    if (state->actions_in_run < UINT32_MAX) state->actions_in_run += 1u;
    input_plan_move(state, event->pos_x, event->pos_y, &state->click);
    state->active_kind = INPUT_ACTIVE_MOVE;
    state->phase = INPUT_PHASE_RUNNING;
}

void input_state_on_click_wanted(input_state *state, const ev_head *head, const guest_input_click_wanted *event) {
    if (input_click_problem(state, head, event).reason != 0) return;
    input_apply_day(state, head->time_us);
    if (state->actions_in_run < UINT32_MAX) state->actions_in_run += 1u;
    if ((event->flags & GUEST_INPUT_FLAG_SUBMIT) != 0) input_record_submit(state, event->site_id);
    input_plan_click(state, event, &state->click);
    state->active_kind = INPUT_ACTIVE_CLICK;
    state->phase = INPUT_PHASE_RUNNING;
}

void input_state_on_type_wanted(input_state *state, const ev_head *head, const guest_input_type_wanted *event,
                                ev_bytes tail) {
    if (event->text_bytes != tail.len || tail.len > GUEST_TEXT_MAX) return;
    if (input_type_problem(state, head, tail.bytes, tail.len).reason != 0) return;
    input_apply_day(state, head->time_us);
    if (state->actions_in_run < UINT32_MAX) state->actions_in_run += 1u;
    memcpy(state->text, tail.bytes, tail.len);
    state->text_bytes = tail.len;
    state->text_pos = 0;
    state->active_kind = INPUT_ACTIVE_TYPE;
    state->phase = INPUT_PHASE_RUNNING;
    input_load_type_char(state);
}

void input_state_on_blob_type_wanted(input_state *state, const ev_head *head,
                                     const guest_input_blob_type_wanted *event) {
    if (input_blob_type_problem(state, head, event).reason != 0) return;
    input_apply_day(state, head->time_us);
    if (state->actions_in_run < UINT32_MAX) state->actions_in_run += 1u;
    memcpy(state->blob_hash, event->blob_hash, EV_BLOB_HASH_BYTES);
    state->blob_offset = event->offset;
    state->blob_length = event->length;
    state->blob_key_total = event->key_events;
    state->blob_key_index = 0u;
    state->active_kind = INPUT_ACTIVE_BLOB_TYPE;
    state->phase = INPUT_PHASE_RUNNING;
}

void input_state_on_key_wanted(input_state *state, const ev_head *head, const guest_input_key_wanted *event) {
    if (input_key_problem(state, head, event).reason != 0) return;
    input_apply_day(state, head->time_us);
    if (state->actions_in_run < UINT32_MAX) state->actions_in_run += 1u;
    if ((event->flags & GUEST_INPUT_FLAG_SUBMIT) != 0) input_record_submit(state, event->site_id);
    state->queue_pos = 0;
    input_fill_key_chord(event, state->queue, &state->queue_len);
    state->active_kind = state->queue_len > 0 ? INPUT_ACTIVE_KEY : INPUT_ACTIVE_IDLE;
    state->phase = INPUT_PHASE_RUNNING;
}

static void input_step_request(input_state *state, uint64_t request_id) {
    state->last_request_id = request_id;
    state->next_request_id = request_id == UINT64_MAX ? 1u : request_id + 1u;
    state->rng_state = input_advance_rng(input_effective_rng(state));
}

void input_state_on_pointer_move(input_state *state, const ev_head *head, const guest_input_pointer_move *event) {
    (void)head;
    state->last_x = event->pos_x;
    state->last_y = event->pos_y;
    input_step_request(state, event->request_id);
    if (state->active_kind != INPUT_ACTIVE_CLICK && state->active_kind != INPUT_ACTIVE_MOVE) return;
    if (state->phase != INPUT_PHASE_RUNNING) return;
    if (state->click.step_index < state->click.path_points) state->click.step_index += 1u;
    if (state->click.step_index >= state->click.path_points) {
        state->phase = state->active_kind == INPUT_ACTIVE_MOVE ? INPUT_PHASE_WAIT_DONE : INPUT_PHASE_PRESS;
    }
}

void input_state_on_button(input_state *state, const ev_head *head, const guest_input_button *event) {
    (void)head;
    input_step_request(state, event->request_id);
    if (state->active_kind != INPUT_ACTIVE_CLICK) return;
    if (state->phase == INPUT_PHASE_PRESS && event->pressed != 0) {
        state->phase = INPUT_PHASE_RELEASE;
        return;
    }
    if (state->phase == INPUT_PHASE_RELEASE && event->pressed == 0) state->phase = INPUT_PHASE_WAIT_DONE;
}

void input_state_on_key(input_state *state, const ev_head *head, const guest_input_key *event) {
    (void)head;
    input_step_request(state, event->request_id);
    if (state->active_kind != INPUT_ACTIVE_TYPE && state->active_kind != INPUT_ACTIVE_KEY) return;
    if (state->phase != INPUT_PHASE_RUNNING) return;
    if (state->queue_pos < state->queue_len) state->queue_pos += 1u;
    if (state->queue_pos < state->queue_len) return;
    if (state->active_kind == INPUT_ACTIVE_KEY) {
        state->phase = INPUT_PHASE_WAIT_DONE;
        return;
    }
    if (state->text_pos <= state->text_bytes && state->text_char_len <= state->text_bytes - state->text_pos) {
        state->text_pos += state->text_char_len;
        input_load_type_char(state);
        return;
    }
    state->phase = INPUT_PHASE_WAIT_DONE;
}

void input_state_on_blob_key(input_state *state, const ev_head *head, const guest_input_blob_key *event) {
    (void)head;
    input_step_request(state, event->request_id);
    if (state->active_kind != INPUT_ACTIVE_BLOB_TYPE || state->phase != INPUT_PHASE_RUNNING) return;
    if (state->blob_key_index < state->blob_key_total) state->blob_key_index += 1u;
    if (state->blob_key_index >= state->blob_key_total) state->phase = INPUT_PHASE_WAIT_DONE;
}

void input_state_on_sent(input_state *state, const ev_head *head, const guest_input_sent *event) {
    (void)head;
    if (state->active_kind == INPUT_ACTIVE_IDLE || event->request_id != state->last_request_id) return;
    if (state->phase == INPUT_PHASE_WAIT_DONE) input_clear_active(state);
}

void input_state_on_failed(input_state *state, const ev_head *head, const guest_input_failed *event) {
    (void)head;
    if (state->active_kind == INPUT_ACTIVE_IDLE || event->request_id != state->last_request_id) return;
    input_clear_active(state);
}

void input_state_on_caps_set(input_state *state, const ev_head *head, const guest_input_caps_set *event) {
    input_apply_day(state, head->time_us);
    state->actions_cap = event->actions_per_run;
    state->runs_cap = event->runs_per_day;
    state->submits_cap = event->submits_per_site_per_day;
    state->caps_set = 1;
    if (state->runs_today < state->runs_cap) state->run_blocked = 0;
}

void input_state_on_seed_set(input_state *state, const ev_head *head, const guest_input_seed_set *event) {
    (void)head;
    state->rng_seed = event->seed;
    state->rng_state = input_mix(event->seed);
}

void input_state_on_frame_set(input_state *state, const ev_head *head, const guest_input_frame_set *event) {
    (void)head;
    state->frame_width = event->width;
    state->frame_height = event->height;
}

void input_state_on_run_started(input_state *state, const ev_head *head, const guest_input_run_started *event) {
    if (state->active_kind != INPUT_ACTIVE_IDLE) return;
    input_apply_day(state, head->time_us);
    if (state->caps_set != 0 && state->runs_today >= state->runs_cap) {
        state->run_blocked = 1;
        return;
    }
    if (state->runs_today < UINT32_MAX) state->runs_today += 1u;
    state->actions_in_run = 0;
    state->run_blocked = 0;
    state->current_run_id = event->run_id;
    state->current_site_id = event->site_id;
}
