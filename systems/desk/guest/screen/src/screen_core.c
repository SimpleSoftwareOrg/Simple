#include <string.h>

#include "systems/desk/guest/screen/src/screen_glue.h"

enum { MISMATCH_WIDTH = 1u << 0, MISMATCH_HEIGHT = 1u << 1, MISMATCH_LIMITS = 1u << 2 };

static screen_problem screen_make_problem(uint16_t reason, uint16_t detail) {
    screen_problem problem = {reason, detail};
    return problem;
}

static bool screen_emit_refused(ev_out *out, uint16_t reason, uint16_t detail) {
    guest_screen_refused event = {.reason = reason, .detail = detail};
    return screen_emit_guest_screen_refused(out, &event);
}

uint16_t screen_detail_u16(uint32_t value) {
    uint32_t capped = value > UINT16_MAX ? UINT16_MAX : value;
    uint16_t result = 0;
    memcpy(&result, &capped, sizeof result);
    return result;
}

bool screen_size_valid(uint32_t width, uint32_t height) {
    return width >= 1u && width <= GUEST_FRAME_DIM_MAX && height >= 1u && height <= GUEST_FRAME_DIM_MAX;
}

static bool screen_frame_valid(const guest_screen_frame *event) {
    if (event->byte_len == 0u || event->byte_len > GUEST_SCREEN_MAX_BYTES) return false;
    if (!screen_size_valid(event->width, event->height)) return false;
    return event->short_lived <= GUEST_SCREEN_FLAG_MAX;
}

static uint64_t screen_effective_next_seq(const screen_state *state) {
    return state->next_frame_seq == 0u ? 1u : state->next_frame_seq;
}

static uint16_t screen_mismatch_detail(const screen_state *state, const guest_screen_captured *event) {
    uint16_t detail = 0;
    if (event->width != state->display_width) detail |= MISMATCH_WIDTH;
    if (event->height != state->display_height) detail |= MISMATCH_HEIGHT;
    return detail;
}

static bool screen_landmark_probe(uint32_t step_num) {
    return step_num == (uint32_t)GUEST_SCREEN_LANDMARK_STEP;
}

static screen_problem screen_wanted_problem(const screen_state *state, const guest_screen_wanted *event) {
    if (state->console_locked != 0u && !screen_landmark_probe(event->step_num)) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_LOCKED, 0);
    }
    if (state->capturing != 0u) return screen_make_problem(GUEST_SCREEN_REFUSE_BUSY, 0);
    if (state->size_set == 0u || state->display_width == 0u || state->display_height == 0u) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_NO_SIZE, 0);
    }
    if (!screen_size_valid(state->display_width, state->display_height)) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_BAD_SIZE, 0);
    }
    if (event->short_lived > GUEST_SCREEN_FLAG_MAX) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_BAD_FLAG, event->short_lived);
    }
    return screen_make_problem(0, 0);
}

static screen_problem screen_captured_problem(const screen_state *state, const guest_screen_captured *event) {
    if (state->console_locked != 0u && !screen_landmark_probe(state->pending_step)) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_LOCKED, 0);
    }
    if (state->size_set == 0u) return screen_make_problem(GUEST_SCREEN_REFUSE_SIZE_MISMATCH, 0);
    if (event->width != state->display_width || event->height != state->display_height) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_SIZE_MISMATCH, screen_mismatch_detail(state, event));
    }
    if (!screen_size_valid(event->width, event->height)) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_SIZE_MISMATCH, MISMATCH_LIMITS);
    }
    if (event->byte_len == 0u) return screen_make_problem(GUEST_SCREEN_REFUSE_EMPTY, 0);
    if (event->byte_len > GUEST_SCREEN_MAX_BYTES) return screen_make_problem(GUEST_SCREEN_REFUSE_TOO_LARGE, 0);
    if (state->pending_short_lived > GUEST_SCREEN_FLAG_MAX) {
        return screen_make_problem(GUEST_SCREEN_REFUSE_BAD_FLAG, state->pending_short_lived);
    }
    return screen_make_problem(0, 0);
}

void screen_on_wanted(const ev_view *view, const ev_head *head, const guest_screen_wanted *event, ev_out *out) {
    const screen_state *state = screen_read_state(view);
    screen_problem problem;
    guest_screen_wanted accepted = {.step_num = event->step_num, .short_lived = event->short_lived};
    (void)head;
    if (state == NULL) return;
    problem = screen_wanted_problem(state, event);
    if (problem.reason != 0u) {
        (void)screen_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    screen_emit_driver_wanted(out, &accepted);
}

void screen_on_captured(const ev_view *view, const ev_head *head, const guest_screen_captured *event, ev_out *out) {
    const screen_state *state = screen_read_state(view);
    guest_screen_frame frame = {0};
    screen_problem problem;
    (void)head;
    if (state == NULL || state->capturing == 0u) return;
    problem = screen_captured_problem(state, event);
    if (problem.reason != 0u) {
        (void)screen_emit_refused(out, problem.reason, problem.detail);
        return;
    }
    frame.frame_seq = screen_effective_next_seq(state);
    frame.step_num = state->pending_step;
    frame.byte_len = event->byte_len;
    frame.width = event->width;
    frame.height = event->height;
    memcpy(frame.hash, event->hash, sizeof frame.hash);
    frame.short_lived = state->pending_short_lived;
    screen_emit_frame(out, &frame);
}

void screen_on_failed(const ev_view *view, const ev_head *head, const guest_screen_failed *event, ev_out *out) {
    const screen_state *state = screen_read_state(view);
    (void)head;
    if (state == NULL || state->capturing == 0u) return;
    (void)screen_emit_refused(out, GUEST_SCREEN_REFUSE_DRIVER, screen_detail_u16(event->reason));
}

void screen_on_size_set(const ev_view *view, const ev_head *head, const guest_screen_size_set *event, ev_out *out) {
    const screen_state *state = screen_read_state(view);
    (void)head;
    if (state == NULL) return;
    if (!screen_size_valid(event->width, event->height)) {
        (void)screen_emit_refused(out, GUEST_SCREEN_REFUSE_BAD_SIZE, 0);
    }
}

static void screen_clear_pending(screen_state *state) {
    state->capturing = 0;
    state->pending_step = 0;
    state->pending_short_lived = 0;
}

void screen_state_on_wanted(screen_state *state, const ev_head *head, const guest_screen_wanted *event) {
    (void)head;
    if (screen_wanted_problem(state, event).reason != 0u) return;
    state->capturing = 1;
    state->pending_step = event->step_num;
    state->pending_short_lived = event->short_lived;
}

void screen_state_on_captured(screen_state *state, const ev_head *head, const guest_screen_captured *event) {
    (void)head;
    (void)event;
    if (state->capturing == 0u) return;
    screen_clear_pending(state);
}

void screen_state_on_failed(screen_state *state, const ev_head *head, const guest_screen_failed *event) {
    (void)head;
    (void)event;
    if (state->capturing == 0u) return;
    screen_clear_pending(state);
}

void screen_state_on_frame(screen_state *state, const ev_head *head, const guest_screen_frame *event) {
    uint32_t slot;
    uint32_t count;
    (void)head;
    if (!screen_frame_valid(event)) return;
    slot = state->history_head % SCREEN_HISTORY_MAX;
    count = state->history_count > SCREEN_HISTORY_MAX ? SCREEN_HISTORY_MAX : state->history_count;
    state->history[slot] = *event;
    state->history_head = (slot + 1u) % SCREEN_HISTORY_MAX;
    if (count < SCREEN_HISTORY_MAX) count += 1u;
    state->history_count = count;
    state->has_frame = 1;
    state->next_frame_seq = event->frame_seq == UINT64_MAX ? 1u : event->frame_seq + 1u;
    if (state->frame_count < UINT64_MAX) state->frame_count += 1u;
    screen_clear_pending(state);
}

void screen_state_on_size_set(screen_state *state, const ev_head *head, const guest_screen_size_set *event) {
    (void)head;
    if (!screen_size_valid(event->width, event->height)) return;
    state->display_width = event->width;
    state->display_height = event->height;
    state->size_set = 1;
}

void screen_state_on_console_locked(screen_state *state, const ev_head *head, const guest_console_locked *event) {
    (void)head;
    (void)event;
    state->console_locked = 1;
}

void screen_state_on_console_unlocked(screen_state *state, const ev_head *head, const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->console_locked = 0;
}

void screen_state_on_started(screen_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    screen_clear_pending(state);
    state->console_locked = 1;
}

void screen_state_on_run_started(screen_state *state, const ev_head *head, const guest_input_run_started *event) {
    (void)head;
    (void)event;
    state->frame_count = 0;
}

bool screen_last_frame(const screen_state *state, guest_screen_frame *out_frame) {
    return screen_history_frame(state, 0u, out_frame);
}

bool screen_history_frame(const screen_state *state, uint32_t age, guest_screen_frame *out_frame) {
    uint32_t count;
    uint32_t head;
    uint32_t offset;
    uint32_t index;
    if (state == NULL || out_frame == NULL || state->has_frame == 0u) return false;
    count = state->history_count > SCREEN_HISTORY_MAX ? SCREEN_HISTORY_MAX : state->history_count;
    if (age >= count) return false;
    head = state->history_head % SCREEN_HISTORY_MAX;
    offset = age + 1u;
    index = (head + SCREEN_HISTORY_MAX - offset) % SCREEN_HISTORY_MAX;
    *out_frame = state->history[index];
    return true;
}

bool screen_is_capturing(const screen_state *state) {
    return state != NULL && state->capturing != 0u;
}

bool screen_is_console_locked(const screen_state *state) {
    return state != NULL && state->console_locked != 0u;
}

uint64_t screen_frame_count(const screen_state *state) {
    return state == NULL ? 0u : state->frame_count;
}

uint32_t screen_history_count(const screen_state *state) {
    if (state == NULL) return 0u;
    return state->history_count > SCREEN_HISTORY_MAX ? SCREEN_HISTORY_MAX : state->history_count;
}
