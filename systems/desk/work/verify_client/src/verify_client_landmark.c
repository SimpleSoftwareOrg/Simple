#include <string.h>

#include "systems/desk/work/screen_rules/screen_rules.h"
#include "systems/desk/work/verify_client/src/verify_client_internal.h"

static verify_client_landmark_playbook *verify_client_landmark_book_find(
    verify_client_landmark *landmark, const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0u; index < VERIFY_CLIENT_LANDMARK_PLAYBOOKS; index++) {
        verify_client_landmark_playbook *book = &landmark->playbooks[index];
        if (book->used != 0u && memcmp(book->playbook_hash, playbook_hash, WORK_HASH_BYTES) == 0) return book;
    }
    return NULL;
}

static verify_client_landmark_playbook *verify_client_landmark_book_slot(
    verify_client_landmark *landmark, const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    verify_client_landmark_playbook *book = verify_client_landmark_book_find(landmark, playbook_hash);
    uint32_t index;
    if (book != NULL) return book;
    index = landmark->cursor % VERIFY_CLIENT_LANDMARK_PLAYBOOKS;
    landmark->cursor = verify_client_rules_landmark_cursor_of(index);
    book = &landmark->playbooks[index];
    memset(book, 0, sizeof *book);
    memcpy(book->playbook_hash, playbook_hash, WORK_HASH_BYTES);
    book->used = 1u;
    return book;
}

void verify_client_landmark_request_clear(verify_client_state *state) {
    if (state == NULL) return;
    memset(&state->landmark.request, 0, sizeof state->landmark.request);
    state->landmark.wait_ticks = 0u;
    state->landmark.wait_active = 0u;
    state->landmark.wait_fresh = 0u;
}

bool verify_client_landmark_step(const work_playbook_loaded *event, ev_bytes steps, uint16_t *out_step) {
    verify_client_rules_landmark_scan scan;
    if (out_step == NULL) return false;
    scan = verify_client_rules_landmark_scan_playbook(event, steps);
    if (scan.valid == 0u || scan.has_step == 0u) return false;
    *out_step = scan.step_index;
    return true;
}

void verify_client_state_on_playbook(verify_client_state *state, const ev_head *head,
                                     const work_playbook_loaded *event, ev_bytes tail) {
    verify_client_rules_landmark_scan scan;
    verify_client_landmark_playbook *book;
    (void)head;
    if (state == NULL) return;
    scan = verify_client_rules_landmark_scan_playbook(event, tail);
    if (scan.valid == 0u) return;
    book = verify_client_landmark_book_slot(&state->landmark, event->playbook_hash);
    book->has_step = scan.has_step;
    book->step_index = scan.step_index;
    if (scan.has_step != 0u) return;
    if (state->landmark.request.open == 0u) return;
    if (memcmp(state->landmark.request.playbook_hash, event->playbook_hash, WORK_HASH_BYTES) != 0) return;
    verify_client_landmark_request_clear(state);
}

void verify_client_state_on_landmark_wanted(verify_client_state *state, const ev_head *head,
                                            const work_guest_landmark_wanted *event) {
    (void)head;
    if (state == NULL || !verify_client_rules_landmark_wanted_ok(event)) return;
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
    next = verify_client_rules_add_sat(state->landmark.wait_ticks, delta);
    state->landmark.wait_ticks = next;
    state->landmark.wait_fresh = 0u;
    if (next >= verify_client_rules_timeout_limit(state->timeout_set, state->timeout_ticks)) verify_client_landmark_request_clear(state);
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

bool verify_client_landmark_match(const verify_client_state *state, const work_verify_asked *event,
                                  uint16_t *out_screen_step, uint16_t *out_position) {
    uint16_t step = 0u;
    if (!verify_client_rules_landmark_match_args(state != NULL, event, out_screen_step, out_position)) return false;
    if (event->run_id != WORK_LANDMARK_RUN_ID) return false;
    if (!verify_client_rules_landmark_request_matches(state->checks.valid, state->landmark.request.open,
                                                      state->landmark.request.playbook_hash, state->checks.playbook_hash)) return false;
    if (!verify_client_landmark_step_of(state, state->checks.playbook_hash, &step)) return false;
    if (!screen_rules_first(state->checks.records, state->checks.count, step, out_position)) return false;
    *out_screen_step = step;
    return true;
}

uint8_t verify_client_landmark_judge(const verify_client_state *state, const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    uint16_t step = 0u;
    uint16_t position = 0u;
    if (state == NULL || playbook_hash == NULL) return VERIFY_CLIENT_JUDGE_NOBODY;
    if (!verify_client_landmark_step_of(state, playbook_hash, &step)) return VERIFY_CLIENT_JUDGE_NOBODY;
    if (state->checks.valid == 0u || memcmp(state->checks.playbook_hash, playbook_hash, WORK_HASH_BYTES) != 0) {
        return VERIFY_CLIENT_JUDGE_MODEL;
    }
    if (!screen_rules_first(state->checks.records, state->checks.count, step, &position)) return VERIFY_CLIENT_JUDGE_MODEL;
    return VERIFY_CLIENT_JUDGE_PICTURE;
}
