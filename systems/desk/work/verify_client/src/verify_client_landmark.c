#include <string.h>

#include "systems/desk/work/screen_rules/screen_rules.h"
#include "systems/desk/work/verify_client/src/verify_client_internal.h"

typedef struct verify_client_landmark_scan {
    uint16_t step_index;
    uint8_t valid;
    uint8_t has_step;
    uint8_t reserved[2];
} verify_client_landmark_scan;

static bool verify_client_landmark_zero(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

static uint32_t verify_client_landmark_add_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

static verify_client_landmark_playbook *verify_client_landmark_book_find(
    verify_client_landmark *landmark, const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0u; index < VERIFY_CLIENT_LANDMARK_PLAYBOOKS; index++) {
        verify_client_landmark_playbook *book = &landmark->playbooks[index];
        if (book->used != 0u && memcmp(book->playbook_hash, playbook_hash, WORK_HASH_BYTES) == 0) return book;
    }
    return NULL;
}

static uint8_t verify_client_landmark_cursor_of(uint32_t index) {
    uint8_t out = 0u;
    uint32_t next = (index + 1u) % VERIFY_CLIENT_LANDMARK_PLAYBOOKS;
    memcpy(&out, &next, sizeof out);
    return out;
}

static verify_client_landmark_playbook *verify_client_landmark_book_slot(
    verify_client_landmark *landmark, const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    verify_client_landmark_playbook *book = verify_client_landmark_book_find(landmark, playbook_hash);
    uint32_t index;
    if (book != NULL) return book;
    index = landmark->cursor % VERIFY_CLIENT_LANDMARK_PLAYBOOKS;
    landmark->cursor = verify_client_landmark_cursor_of(index);
    book = &landmark->playbooks[index];
    memset(book, 0, sizeof *book);
    memcpy(book->playbook_hash, playbook_hash, WORK_HASH_BYTES);
    book->used = 1u;
    return book;
}

static bool verify_client_landmark_scan_header(const work_playbook_loaded *event, ev_bytes tail) {
    uint32_t expected;
    if (event == NULL || tail.bytes == NULL) return false;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return false;
    if (event->gate_step >= event->step_count) return false;
    expected = (uint32_t)event->step_count * WORK_STEP_BYTES;
    return tail.len == expected;
}

static bool verify_client_landmark_scan_step(const unsigned char *bytes, uint16_t index, uint16_t *out_step) {
    work_step step;
    memcpy(&step, bytes + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
    if ((step.flags & WORK_STEP_FLAG_LANDMARK) == 0u && step.question_code != WORK_QID_SESSION_ALIVE) return false;
    *out_step = index;
    return true;
}

static verify_client_landmark_scan verify_client_landmark_scan_playbook(
    const work_playbook_loaded *event, ev_bytes tail) {
    verify_client_landmark_scan scan = {0};
    if (!verify_client_landmark_scan_header(event, tail)) return scan;
    scan.valid = 1u;
    for (uint16_t index = 0u; index < event->step_count; index++) {
        if (!verify_client_landmark_scan_step(tail.bytes, index, &scan.step_index)) continue;
        scan.has_step = 1u;
        return scan;
    }
    return scan;
}

void verify_client_landmark_request_clear(verify_client_state *state) {
    if (state == NULL) return;
    memset(&state->landmark.request, 0, sizeof state->landmark.request);
    state->landmark.wait_ticks = 0u;
    state->landmark.wait_active = 0u;
    state->landmark.wait_fresh = 0u;
}

void verify_client_state_on_playbook(verify_client_state *state, const ev_head *head,
                                     const work_playbook_loaded *event, ev_bytes tail) {
    verify_client_landmark_scan scan;
    verify_client_landmark_playbook *book;
    (void)head;
    if (state == NULL) return;
    scan = verify_client_landmark_scan_playbook(event, tail);
    if (scan.valid == 0u) return;
    book = verify_client_landmark_book_slot(&state->landmark, event->playbook_hash);
    book->has_step = scan.has_step;
    book->step_index = scan.step_index;
    if (scan.has_step != 0u) return;
    if (state->landmark.request.open == 0u) return;
    if (memcmp(state->landmark.request.playbook_hash, event->playbook_hash, WORK_HASH_BYTES) != 0) return;
    verify_client_landmark_request_clear(state);
}

static bool verify_client_landmark_wanted_ok(const work_guest_landmark_wanted *event) {
    if (event == NULL) return false;
    if (event->check_id == 0u || event->site_id == 0u) return false;
    return verify_client_landmark_zero(event->reserved, sizeof event->reserved);
}

void verify_client_state_on_landmark_wanted(verify_client_state *state, const ev_head *head,
                                            const work_guest_landmark_wanted *event) {
    (void)head;
    if (state == NULL || !verify_client_landmark_wanted_ok(event)) return;
    verify_client_landmark_request_clear(state);
    memcpy(state->landmark.request.playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    state->landmark.request.open = 1u;
}

void verify_client_state_on_verify_replied(verify_client_state *state, const ev_head *head,
                                           const work_verify_replied *event) {
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->question_kind != WORK_QKIND_LANDMARK) return;
    if (event->question_code != WORK_QID_SESSION_ALIVE) return;
    verify_client_landmark_request_clear(state);
}

void verify_client_state_on_console_lock_closed(verify_client_state *state, const ev_head *head,
                                                const work_guest_console_locked *event) {
    (void)head;
    (void)event;
    verify_client_landmark_request_clear(state);
}

void verify_client_state_on_unlock_cleared(verify_client_state *state, const ev_head *head,
                                           const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    verify_client_landmark_request_clear(state);
}

void verify_client_state_on_refusal_cleared(verify_client_state *state, const ev_head *head,
                                            const work_guest_screen_refused *event) {
    (void)head;
    (void)event;
    verify_client_landmark_request_clear(state);
}

static void verify_client_landmark_tick(verify_client_state *state, uint32_t delta) {
    uint32_t next;
    if (state->landmark.wait_active == 0u) return;
    next = verify_client_landmark_add_sat(state->landmark.wait_ticks, delta);
    state->landmark.wait_ticks = next;
    state->landmark.wait_fresh = 0u;
    if (next >= verify_client_timeout_limit(state)) verify_client_landmark_request_clear(state);
}

void verify_client_landmark_clock_tick(verify_client_state *state, const clock_tick *event) {
    uint32_t delta;
    if (state == NULL || event == NULL || state->landmark.wait_active == 0u) return;
    delta = state->landmark.wait_fresh != 0u ? 1u : (event->missed == UINT32_MAX ? UINT32_MAX : event->missed + 1u);
    verify_client_landmark_tick(state, delta);
}

void verify_client_state_on_work_tick(verify_client_state *state, const ev_head *head, const work_tick *event) {
    (void)head;
    if (state == NULL || event == NULL || state->landmark.wait_active == 0u) return;
    verify_client_landmark_tick(state, event->count);
}

void verify_client_landmark_screen_frame(verify_client_state *state, const work_guest_screen_frame *event) {
    if (state == NULL || event == NULL || state->landmark.request.open == 0u) return;
    if (event->step_num != (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return;
    state->landmark.wait_ticks = 0u;
    state->landmark.wait_fresh = 1u;
    state->landmark.wait_active = 1u;
}

static bool verify_client_landmark_step_of(const verify_client_state *state,
                                           const uint8_t playbook_hash[WORK_HASH_BYTES],
                                           uint16_t *out_step) {
    for (uint32_t index = 0u; index < VERIFY_CLIENT_LANDMARK_PLAYBOOKS; index++) {
        const verify_client_landmark_playbook *book = &state->landmark.playbooks[index];
        if (book->used == 0u || book->has_step == 0u) continue;
        if (memcmp(book->playbook_hash, playbook_hash, WORK_HASH_BYTES) != 0) continue;
        *out_step = book->step_index;
        return true;
    }
    return false;
}

static bool verify_client_landmark_request_matches(const verify_client_state *state) {
    if (state->checks.valid == 0u) return false;
    if (state->landmark.request.open == 0u) return false;
    return memcmp(state->landmark.request.playbook_hash, state->checks.playbook_hash, WORK_HASH_BYTES) == 0;
}

static bool verify_client_landmark_match_args(const verify_client_state *state, const work_verify_asked *event,
                                              const uint16_t *screen_step, const uint16_t *position) {
    if (state == NULL || event == NULL) return false;
    return screen_step != NULL && position != NULL;
}

bool verify_client_landmark_match(const verify_client_state *state, const work_verify_asked *event,
                                  uint16_t *out_screen_step, uint16_t *out_position) {
    uint16_t step = 0u;
    if (!verify_client_landmark_match_args(state, event, out_screen_step, out_position)) return false;
    if (event->run_id != WORK_LANDMARK_RUN_ID) return false;
    if (!verify_client_landmark_request_matches(state)) return false;
    if (!verify_client_landmark_step_of(state, state->checks.playbook_hash, &step)) return false;
    if (!screen_rules_first(state->checks.records, state->checks.count, step, out_position)) return false;
    *out_screen_step = step;
    return true;
}
