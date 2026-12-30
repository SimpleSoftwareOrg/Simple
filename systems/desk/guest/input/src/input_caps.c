#include <string.h>

#include "systems/desk/guest/input/src/input_glue.h"

enum { BLOB_QUOTES_BYTES = sizeof "\"\"" - 1, KEY_EVENTS_OF_A_PRESS = 2, KEY_EVENTS_OF_A_BYTE_MAX = 2 * KEY_EVENTS_OF_A_PRESS };

static const int64_t input_day_micros = INT64_C(86400000000);

int64_t input_floor_day(int64_t time_us) {
    int64_t day = time_us / input_day_micros;
    if (time_us % input_day_micros < 0) day -= 1;
    return day;
}

bool input_day_advances(const input_state *state, int64_t time_us, int64_t *new_day) {
    int64_t day;
    if (time_us == INT64_MIN) return false;
    day = input_floor_day(time_us);
    *new_day = day;
    return state->has_day == 0 || day > state->current_day;
}

void input_apply_day(input_state *state, int64_t time_us) {
    int64_t new_day = 0;
    if (!input_day_advances(state, time_us, &new_day)) return;
    if (state->has_day != 0) {
        state->runs_today = 0;
        state->run_blocked = 0;
        state->site_count = 0;
        memset(state->sites, 0, sizeof state->sites);
    }
    state->current_day = new_day;
    state->has_day = 1;
}

uint32_t input_site_submits(const input_state *state, uint16_t site_id, bool *full_new) {
    uint32_t count = state->site_count > INPUT_SITES_MAX ? INPUT_SITES_MAX : state->site_count;
    *full_new = false;
    for (uint32_t index = 0; index < count; index++) {
        if (state->sites[index].site_id == site_id) return state->sites[index].submits;
    }
    *full_new = count >= INPUT_SITES_MAX;
    return 0;
}

void input_record_submit(input_state *state, uint16_t site_id) {
    uint32_t count = state->site_count > INPUT_SITES_MAX ? INPUT_SITES_MAX : state->site_count;
    for (uint32_t index = 0; index < count; index++) {
        if (state->sites[index].site_id == site_id) {
            if (state->sites[index].submits < UINT32_MAX) state->sites[index].submits += 1u;
            return;
        }
    }
    if (count >= INPUT_SITES_MAX) return;
    state->sites[count].site_id = site_id;
    state->sites[count].reserved = 0;
    state->sites[count].submits = 1u;
    state->site_count = count + 1u;
}

static bool input_day_resets_caps(const input_state *state, int64_t time_us) {
    int64_t new_day = 0;
    return state->has_day != 0 && input_day_advances(state, time_us, &new_day);
}

static input_problem input_make_problem(uint16_t reason, uint16_t detail) {
    input_problem problem = {reason, detail};
    return problem;
}

uint16_t input_detail_u16(uint32_t value) {
    uint32_t capped = value > UINT16_MAX ? UINT16_MAX : value;
    uint16_t result = 0;
    memcpy(&result, &capped, sizeof result);
    return result;
}

static input_problem input_submit_problem(const input_state *state, bool resets, uint16_t site_id) {
    bool full_new = false;
    uint32_t submits = resets ? 0u : input_site_submits(state, site_id, &full_new);
    if (full_new) return input_make_problem(GUEST_REFUSE_CAP_SITES, site_id);
    if (state->caps_set != 0 && submits >= state->submits_cap) {
        return input_make_problem(GUEST_REFUSE_CAP_SUBMITS, site_id);
    }
    return input_make_problem(0, 0);
}

input_problem input_cap_problem(const input_state *state, int64_t time_us, uint16_t site_id, uint8_t flags) {
    bool resets = input_day_resets_caps(state, time_us);
    if (state->caps_set != 0) {
        bool blocked = !resets && (state->run_blocked != 0 || state->runs_today > state->runs_cap);
        if (blocked) return input_make_problem(GUEST_REFUSE_CAP_RUNS, input_detail_u16(state->runs_cap));
        if (state->actions_in_run >= state->actions_cap) {
            return input_make_problem(GUEST_REFUSE_CAP_ACTIONS, input_detail_u16(state->actions_cap));
        }
    }
    if ((flags & GUEST_INPUT_FLAG_SUBMIT) != 0) return input_submit_problem(state, resets, site_id);
    return input_make_problem(0, 0);
}

input_problem input_move_problem(const input_state *state, const ev_head *head,
                                 const guest_input_move_wanted *event) {
    input_problem cap;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    cap = input_cap_problem(state, head->time_us, event->site_id, 0u);
    if (cap.reason != 0) return cap;
    if (state->frame_width == 0 || state->frame_height == 0) return input_make_problem(GUEST_REFUSE_NO_FRAME, 0);
    if (event->pos_x >= state->frame_width || event->pos_y >= state->frame_height) {
        return input_make_problem(GUEST_REFUSE_BOUNDS, 0);
    }
    return input_make_problem(0, 0);
}

input_problem input_click_problem(const input_state *state, const ev_head *head,
                                  const guest_input_click_wanted *event) {
    input_problem cap;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    cap = input_cap_problem(state, head->time_us, event->site_id, event->flags);
    if (cap.reason != 0) return cap;
    if (state->frame_width == 0 || state->frame_height == 0) return input_make_problem(GUEST_REFUSE_NO_FRAME, 0);
    if (event->button < GUEST_BTN_LEFT || event->button > GUEST_BTN_RIGHT) {
        return input_make_problem(GUEST_REFUSE_BAD_BUTTON, event->button);
    }
    if (event->pos_x >= state->frame_width || event->pos_y >= state->frame_height) {
        return input_make_problem(GUEST_REFUSE_BOUNDS, 0);
    }
    return input_make_problem(0, 0);
}

input_problem input_type_problem(const input_state *state, const ev_head *head, const uint8_t *tail, uint32_t len) {
    input_problem cap;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    cap = input_cap_problem(state, head->time_us, state->current_site_id, 0);
    if (cap.reason != 0) return cap;
    if (tail == NULL || !input_text_valid(tail, len) || !input_text_fits_field(tail, len)) {
        return input_make_problem(GUEST_REFUSE_BAD_TEXT, input_detail_u16(len));
    }
    return input_make_problem(0, 0);
}

static bool input_blob_hash_nonzero(const uint8_t blob_hash[EV_BLOB_HASH_BYTES]) {
    for (uint32_t idx = 0u; idx < EV_BLOB_HASH_BYTES; idx++) {
        if (blob_hash[idx] != 0u) return true;
    }
    return false;
}

input_problem input_blob_type_problem(const input_state *state, const ev_head *head,
                                      const guest_input_blob_type_wanted *event) {
    input_problem cap;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    cap = input_cap_problem(state, head->time_us, event->site_id, 0u);
    if (cap.reason != 0) return cap;
    if (!input_blob_hash_nonzero(event->blob_hash) || event->length < BLOB_QUOTES_BYTES || event->length > GUEST_BLOB_TEXT_MAX) {
        return input_make_problem(GUEST_REFUSE_BAD_TEXT, input_detail_u16(event->length));
    }
    if (event->offset > GUEST_BLOB_TEXT_MAX - event->length || event->key_events < KEY_EVENTS_OF_A_PRESS ||
        (event->key_events & 1u) != 0u || event->key_events > (event->length - BLOB_QUOTES_BYTES) * KEY_EVENTS_OF_A_BYTE_MAX) {
        return input_make_problem(GUEST_REFUSE_BAD_TEXT, input_detail_u16(event->key_events));
    }
    return input_make_problem(0, 0);
}

input_problem input_key_problem(const input_state *state, const ev_head *head, const guest_input_key_wanted *event) {
    input_problem cap;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    cap = input_cap_problem(state, head->time_us, event->site_id, event->flags);
    if (cap.reason != 0) return cap;
    return input_key_wanted_problem(event);
}

input_problem input_run_problem(const input_state *state, const ev_head *head) {
    bool resets = input_day_resets_caps(state, head->time_us);
    uint32_t runs = resets ? 0u : state->runs_today;
    if (state->active_kind != INPUT_ACTIVE_IDLE) return input_make_problem(GUEST_REFUSE_BUSY, state->active_kind);
    if (state->caps_set != 0 && runs >= state->runs_cap) {
        return input_make_problem(GUEST_REFUSE_CAP_RUNS, input_detail_u16(state->runs_cap));
    }
    return input_make_problem(0, 0);
}
