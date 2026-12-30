#include <string.h>

#include "systems/desk/guest/console_lock/src/console_lock_glue.h"

static void console_lock_emit_site_check(const console_lock_state *state, const console_site_entry *site,
                                         ev_out *out) {
    guest_console_landmark_wanted wanted = {0};
    wanted.check_id = console_lock_next_check_id(state);
    memcpy(wanted.playbook_hash, site->playbook_hash, sizeof wanted.playbook_hash);
    wanted.landmark_code = site->landmark_code;
    wanted.site_id = site->site_id;
    console_lock_emit_landmark_wanted(out, &wanted);
}

static void console_lock_clear_active_flow(console_lock_state *state) {
    state->work_allowed = 0;
    state->rest_remaining = 0;
    state->rest_fresh = 0u;
    state->awaiting_check = 0;
    state->stop_emitted = 0;
    console_lock_reset_sites(state);
}

static void console_lock_send_locked(ev_out *out) {
    guest_console_locked locked = {{0}};
    console_lock_emit_locked(out, &locked);
}

static void console_lock_send_unlocked(ev_out *out) {
    guest_console_unlocked unlocked = {{0}};
    console_lock_emit_unlocked(out, &unlocked);
}

static void console_lock_send_stop(ev_out *out, uint16_t site_id) {
    guest_console_stop_requested stop = {.reason = GUEST_STOP_SIGNIN, .site_id = site_id, .reserved = {0}};
    console_lock_emit_stop_requested(out, &stop);
}

void console_lock_on_probed(const ev_view *view, const ev_head *head, const guest_console_probed *event, ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    uint8_t status = console_lock_norm_probe(event->status);
    (void)head;
    if (state == NULL) return;
    if (status != GUEST_CONSOLE_PROBE_FREE) {
        if (state->locked_emitted == 0u) console_lock_send_locked(out);
        return;
    }
    if (!console_lock_probe_free_fresh(state) &&
        console_lock_rest_ticks(state) == 0u && console_lock_site_count(state) > 0u) {
        console_lock_emit_site_check(state, &state->sites[0], out);
    }
    clockwake_after_step(out, GUEST_CLOCK_WAKE, (clockwake_need){1u, false}, state->wake_s);
}

static bool console_lock_silent(const console_lock_state *state, uint64_t advance) {
    return console_lock_sat_add_u32(state->ticks_since_probe, advance) > console_lock_probe_limit(state);
}

static bool console_lock_goes_on(const console_lock_state *state, uint32_t missed) {
    if (console_lock_silent(state, (uint64_t)1u + (uint64_t)missed)) return false;
    return console_lock_probe_free_fresh(state) || state->locked_emitted == 0u;
}

static void console_lock_step_tick(const console_lock_state *state, uint32_t missed, ev_out *out) {
    uint64_t advance = (uint64_t)1u + (uint64_t)missed;
    if (console_lock_silent(state, advance)) {
        if (state->locked_emitted == 0u) console_lock_send_locked(out);
        return;
    }
    if (!console_lock_probe_free_fresh(state)) return;
    if (state->work_allowed == 0u && state->stop_emitted == 0u && state->awaiting_check == 0u &&
        console_lock_rest_after_tick(state, advance) == 0u) {
        uint32_t next = console_lock_next_pending(state, 0u, false);
        if (next < CONSOLE_SITES_MAX) console_lock_emit_site_check(state, &state->sites[next], out);
    }
}

void console_lock_on_tick(const ev_view *view, const ev_head *head, const guest_console_tick *event, ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    (void)head;
    if (state == NULL) return;
    console_lock_step_tick(state, event->missed, out);
}

void console_lock_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    (void)head;
    if (state == NULL) return;
    console_lock_step_tick(state, event->missed, out);
    if (console_lock_goes_on(state, event->missed)) {
        clockwake_after_tick(out, GUEST_CLOCK_WAKE, (clockwake_need){1u, false}, event);
    }
}

void console_lock_on_settings_set(const ev_view *view, const ev_head *head, const guest_console_settings_set *event,
                                  ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}

static void console_lock_emit_taken_back(const console_lock_state *state, uint16_t site_id, ev_out *out) {
    if (state->locked_emitted != 0u || console_lock_find_site(state, site_id) >= CONSOLE_SITES_MAX) return;
    console_lock_send_locked(out);
}

void console_lock_on_landmark_set(const ev_view *view, const ev_head *head, const guest_console_landmark_set *event,
                                  ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    console_site_entry entry = {0};
    (void)head;
    if (state == NULL) return;
    if (console_lock_takes_back(event)) {
        console_lock_emit_taken_back(state, event->site_id, out);
        return;
    }
    if (console_lock_site_count(state) != 0u) return;
    if (!console_lock_probe_free_fresh(state) || state->rest_remaining != 0u) return;
    if (state->work_allowed != 0u || state->awaiting_check != 0u || state->stop_emitted != 0u) return;
    memcpy(entry.playbook_hash, event->playbook_hash, sizeof entry.playbook_hash);
    entry.landmark_code = event->landmark_code;
    entry.site_id = event->site_id;
    console_lock_emit_site_check(state, &entry, out);
}

void console_lock_on_landmark_checked(const ev_view *view, const ev_head *head,
                                      const guest_console_landmark_checked *event, ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    uint32_t next;
    (void)head;
    if (state == NULL || !console_lock_check_matches(state, event)) return;
    if (event->passed != GUEST_LANDMARK_PASSED) {
        console_lock_send_stop(out, event->site_id);
        return;
    }
    next = console_lock_next_pending(state, event->site_id, true);
    if (next < CONSOLE_SITES_MAX) {
        console_lock_emit_site_check(state, &state->sites[next], out);
        return;
    }
    if (console_lock_site_count(state) > 0u) console_lock_send_unlocked(out);
}

void console_lock_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const console_lock_state *state = console_lock_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL) return;
    if (state->locked_emitted == 0u) console_lock_send_locked(out);
}

static void console_lock_fold_free_probe(console_lock_state *state, const guest_console_probed *event) {
    state->last_change_time_us = event->probe_time_us;
    state->last_probe = GUEST_CONSOLE_PROBE_FREE;
    state->in_held_episode = 0u;
    console_lock_clear_active_flow(state);
    state->rest_remaining = console_lock_rest_ticks(state);
    state->rest_fresh = state->rest_remaining > 0u ? 1u : 0u;
}

void console_lock_state_on_probed(console_lock_state *state, const ev_head *head, const guest_console_probed *event) {
    uint8_t status = console_lock_norm_probe(event->status);
    bool was_fresh_free = console_lock_probe_free_fresh(state);
    (void)head;
    state->ticks_since_probe = 0u;
    state->probe_timed_out = 0u;
    if (status == GUEST_CONSOLE_PROBE_FREE) {
        if (!was_fresh_free) console_lock_fold_free_probe(state, event);
        return;
    }
    if (state->last_probe != status || state->work_allowed != 0u) state->last_change_time_us = event->probe_time_us;
    if (status == GUEST_CONSOLE_PROBE_HELD && state->in_held_episode == 0u) {
        state->connect_count = console_lock_sat_add_u64(state->connect_count, 1u);
        state->in_held_episode = 1u;
    }
    state->last_probe = status;
    console_lock_clear_active_flow(state);
}

static void console_lock_fold_timeout(console_lock_state *state, int64_t time_us, uint64_t advance) {
    if (state->probe_timed_out == 0u && state->last_probe == GUEST_CONSOLE_PROBE_FREE) {
        state->last_change_time_us = time_us;
    }
    state->probe_timed_out = 1u;
    console_lock_clear_active_flow(state);
    state->held_ticks = console_lock_sat_add_u64(state->held_ticks, advance);
}

void console_lock_state_on_tick(console_lock_state *state, const ev_head *head, const guest_console_tick *event) {
    uint64_t advance = (uint64_t)1u + (uint64_t)event->missed;
    uint32_t new_silence = console_lock_sat_add_u32(state->ticks_since_probe, advance);
    state->ticks_since_probe = new_silence;
    if (new_silence > console_lock_probe_limit(state)) {
        console_lock_fold_timeout(state, head->time_us, advance);
        return;
    }
    if (state->last_probe != GUEST_CONSOLE_PROBE_FREE) {
        state->held_ticks = console_lock_sat_add_u64(state->held_ticks, advance);
        return;
    }
    if (state->work_allowed == 0u && state->rest_remaining > 0u) {
        state->rest_remaining = console_lock_rest_after_tick(state, advance);
    }
    state->rest_fresh = 0u;
}

void console_lock_state_on_clock_tick(console_lock_state *state, const ev_head *head, const clock_tick *event) {
    guest_console_tick legacy = {.missed = event->missed, .reserved = {0}};
    state->wake_s = 0u;
    console_lock_state_on_tick(state, head, &legacy);
}

void console_lock_state_on_clock_wake(console_lock_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void console_lock_state_on_settings_set(console_lock_state *state, const ev_head *head,
                                        const guest_console_settings_set *event) {
    (void)head;
    if (!console_lock_settings_valid(event)) return;
    state->probe_limit_ticks = event->probe_limit_ticks;
    state->rest_ticks = event->rest_ticks;
    state->settings_set = 1u;
}

void console_lock_state_on_lm_set(console_lock_state *state, const ev_head *head,
                                  const guest_console_landmark_set *event) {
    uint32_t count = console_lock_site_count(state);
    uint32_t index = console_lock_find_site(state, event->site_id);
    (void)head;
    if (console_lock_takes_back(event)) {
        console_lock_forget_site(state, event->site_id);
        return;
    }
    if (index >= CONSOLE_SITES_MAX) {
        if (count >= CONSOLE_SITES_MAX) return;
        index = count;
        state->site_count = count + 1u;
    }
    memcpy(state->sites[index].playbook_hash, event->playbook_hash, sizeof state->sites[index].playbook_hash);
    state->sites[index].landmark_code = event->landmark_code;
    state->sites[index].site_id = event->site_id;
    state->sites[index].check_state = CONSOLE_SITE_PENDING;
    if (state->awaiting_check != 0u && state->active_site_id == event->site_id) state->awaiting_check = 0u;
}

void console_lock_state_on_lm_want(console_lock_state *state, const ev_head *head,
                                   const guest_console_landmark_wanted *event) {
    (void)head;
    state->awaiting_check = 1u;
    state->active_check_id = event->check_id;
    state->active_site_id = event->site_id;
    state->next_check_id = event->check_id == UINT64_MAX ? 1u : event->check_id + 1u;
}

void console_lock_state_on_lm_check(console_lock_state *state, const ev_head *head,
                                    const guest_console_landmark_checked *event) {
    uint32_t index;
    (void)head;
    if (!console_lock_check_matches(state, event)) return;
    state->awaiting_check = 0u;
    index = console_lock_find_site(state, event->site_id);
    if (event->passed == GUEST_LANDMARK_PASSED) {
        if (index < CONSOLE_SITES_MAX) state->sites[index].check_state = CONSOLE_SITE_PASSED;
        state->last_landmark = CONSOLE_LANDMARK_PASSED;
        return;
    }
    if (index < CONSOLE_SITES_MAX) state->sites[index].check_state = CONSOLE_SITE_FAILED;
    state->last_landmark = CONSOLE_LANDMARK_FAILED;
    state->work_allowed = 0u;
}

void console_lock_state_on_locked(console_lock_state *state, const ev_head *head, const guest_console_locked *event) {
    (void)head;
    (void)event;
    state->locked_emitted = 1u;
    state->work_allowed = 0u;
}

void console_lock_state_on_unlocked(console_lock_state *state, const ev_head *head,
                                    const guest_console_unlocked *event) {
    (void)event;
    state->locked_emitted = 0u;
    state->work_allowed = 1u;
    state->last_change_time_us = head->time_us;
}

void console_lock_state_on_stop_requested(console_lock_state *state, const ev_head *head,
                                          const guest_console_stop_requested *event) {
    (void)head;
    (void)event;
    state->stop_emitted = 1u;
    state->work_allowed = 0u;
}

void console_lock_state_on_started(console_lock_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->last_probe = 0u;
    state->probe_timed_out = 0u;
    state->ticks_since_probe = 0u;
    state->in_held_episode = 0u;
    state->wake_s = 0u;
    console_lock_clear_active_flow(state);
}
