#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static void refresh_wake(schedule_state *state) {
    schedule_recompute_wake(state, state->last_tick_utc, state->has_tick != 0, 0u);
}

static uint32_t ensure_post_slot(schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = schedule_find_post_slot(state, post_id);
    if (slot != SCHEDULE_NO_SLOT) return slot;
    slot = schedule_safe_post_count(state);
    if (slot >= SCHEDULE_POSTS_CAP) return SCHEDULE_NO_SLOT;
    memset(&state->entries[slot], 0, sizeof state->entries[slot]);
    memcpy(state->entries[slot].post_id, post_id, EDITORIAL_ID_BYTES);
    state->post_count = slot + 1u;
    (void)schedule_insert_post_index(state, post_id, slot);
    return slot;
}

static bool valid_note_event(uint8_t actor, uint32_t person, uint16_t note_bytes, uint32_t tail_len) {
    if (note_bytes > EDITORIAL_NOTE_MAX || tail_len != note_bytes) return false;
    if (actor != EDITORIAL_ORIGIN_SYSTEM && actor != EDITORIAL_ORIGIN_PERSON) return false;
    return (actor == EDITORIAL_ORIGIN_PERSON) == (person != 0);
}

static bool check_approved_transition(const schedule_state *state, uint32_t slot, uint32_t revision) {
    const schedule_entry *entry = &state->entries[slot];
    if (entry->state == 0) return true;
    return revision > entry->revision;
}

static void store_approved_entry(schedule_entry *entry, uint32_t revision) {
    entry->due_utc = 0;
    entry->revision = revision;
    entry->state = EDITORIAL_POST_APPROVED_STATE;
    entry->channel = 0;
    entry->fired = 0;
    entry->missed = 0;
}

void schedule_state_on_post_approved(void *raw_state, const ev_head *head, const editorial_post_approved *event) {
    schedule_state *state = raw_state;
    uint32_t slot;
    if (state == NULL || event == NULL) return;
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0 || event->person == 0) {
        schedule_bump(&state->unapplied);
        return;
    }
    slot = ensure_post_slot(state, event->post_id);
    if (slot == SCHEDULE_NO_SLOT || !check_approved_transition(state, slot, event->revision)) {
        schedule_bump(&state->unapplied);
        return;
    }
    state->planned_at[slot] = head == NULL ? 0 : head->seq;
    store_approved_entry(&state->entries[slot], event->revision);
    refresh_wake(state);
}

static bool valid_scheduled_entry(const schedule_entry *entry, const editorial_post_scheduled *event) {
    if (entry->revision != event->revision) return false;
    if (entry->state == EDITORIAL_POST_APPROVED_STATE) return true;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return entry->channel == event->channel && (entry->fired != SCHEDULE_FIRED || entry->missed != 0);
}

static bool valid_scheduled_fields(const editorial_post_scheduled *event) {
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    return schedule_is_zero(event->reserved, sizeof event->reserved);
}

static bool may_leave_again(const schedule_entry *entry) {
    return entry->missed != 0 || entry->fired == SCHEDULE_FIRED_AGAIN || entry->fired == SCHEDULE_KEPT_BACK;
}

static uint8_t fired_when_scheduled(const schedule_state *state, const schedule_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id) ||
        schedule_find_fired_slot(state, pub_id) == SCHEDULE_NO_SLOT) return SCHEDULE_NOT_FIRED;
    return may_leave_again(entry) ? SCHEDULE_FIRED_AGAIN : SCHEDULE_FIRED;
}

static void apply_scheduled_slot(schedule_state *state, uint32_t slot, const editorial_post_scheduled *event) {
    state->entries[slot].state = EDITORIAL_POST_SCHEDULED_STATE;
    state->entries[slot].due_utc = event->due_utc;
    state->entries[slot].channel = event->channel;
    state->entries[slot].fired = fired_when_scheduled(state, &state->entries[slot]);
    state->entries[slot].missed = 0;
    refresh_wake(state);
}

void schedule_state_on_post_scheduled(void *raw_state, const ev_head *head, const editorial_post_scheduled *event) {
    schedule_state *state = raw_state;
    uint32_t slot;
    if (state == NULL || event == NULL || !valid_scheduled_fields(event)) {
        if (state != NULL) schedule_bump(&state->unapplied);
        return;
    }
    slot = schedule_find_post_slot(state, event->post_id);
    if (slot == SCHEDULE_NO_SLOT || !valid_scheduled_entry(&state->entries[slot], event)) {
        schedule_bump(&state->unapplied);
        return;
    }
    state->planned_at[slot] = head == NULL ? 0 : head->seq;
    apply_scheduled_slot(state, slot, event);
}

static bool can_close_revision(const schedule_entry *entry, uint32_t revision) {
    if (entry->revision != revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void close_post(schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision,
                       uint8_t next_state) {
    uint32_t slot = schedule_find_post_slot(state, post_id);
    if (slot == SCHEDULE_NO_SLOT || !can_close_revision(&state->entries[slot], revision)) {
        schedule_bump(&state->unapplied);
        return;
    }
    state->entries[slot].state = next_state;
    state->entries[slot].due_utc = 0;
    state->entries[slot].fired = 0;
    state->entries[slot].missed = 0;
    refresh_wake(state);
}

static bool valid_stale_fields(const editorial_post_stale *event) {
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->reason < EDITORIAL_STALE_EVENT_CHANGED || event->reason > EDITORIAL_STALE_PERSON_EDITS) {
        return false;
    }
    return schedule_is_zero(event->reserved, sizeof event->reserved);
}

void schedule_state_on_post_stale(void *raw_state, const ev_head *head, const editorial_post_stale *event) {
    schedule_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!valid_stale_fields(event)) {
        schedule_bump(&state->unapplied);
        return;
    }
    close_post(state, event->post_id, event->revision, EDITORIAL_POST_STALE_STATE);
}

static bool valid_withdrawn_fields(const editorial_post_withdrawn *event, uint32_t tail_len) {
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->reason < EDITORIAL_WITHDRAW_PERSON || event->reason > EDITORIAL_WITHDRAW_SUPERSEDED) return false;
    if (!schedule_is_zero(event->reserved, sizeof event->reserved)) return false;
    return valid_note_event(event->actor, event->person, event->note_bytes, tail_len);
}

void schedule_state_on_post_withdrawn(void *raw_state, const ev_head *head, const editorial_post_withdrawn *event,
                                      ev_bytes tail) {
    schedule_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!valid_withdrawn_fields(event, tail.len)) {
        schedule_bump(&state->unapplied);
        return;
    }
    close_post(state, event->post_id, event->revision, EDITORIAL_POST_WITHDRAWN_STATE);
}

static bool valid_rejected_fields(const editorial_post_rejected *event, uint32_t tail_len) {
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->reason < EDITORIAL_POST_REJECT_DECLINED || event->reason > EDITORIAL_POST_REJECT_CADENCE_LIMIT) {
        return false;
    }
    if (!schedule_is_zero(event->reserved, sizeof event->reserved)) return false;
    return valid_note_event(event->actor, event->person, event->note_bytes, tail_len);
}

void schedule_state_on_post_rejected(void *raw_state, const ev_head *head, const editorial_post_rejected *event,
                                     ev_bytes tail) {
    schedule_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!valid_rejected_fields(event, tail.len)) {
        schedule_bump(&state->unapplied);
        return;
    }
    close_post(state, event->post_id, event->revision, EDITORIAL_POST_REJECTED_STATE);
}

static bool valid_pub_due_event(const editorial_pub_due *event) {
    uint8_t expected[EDITORIAL_ID_BYTES];
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return false;
    if (event->attempt > EDITORIAL_ATTEMPTS_MAX) return false;
    if (!publications_key(event->post_id, event->revision, event->channel, expected)) return false;
    return memcmp(event->pub_id, expected, EDITORIAL_ID_BYTES) == 0;
}

void schedule_state_on_pub_due(void *raw_state, const ev_head *head, const editorial_pub_due *event) {
    schedule_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL || !valid_pub_due_event(event)) {
        if (state != NULL) schedule_bump(&state->unapplied);
        return;
    }
    if (!schedule_insert_fired(state, event->pub_id)) schedule_bump(&state->unapplied);
    slot = schedule_find_post_slot(state, event->post_id);
    if (slot != SCHEDULE_NO_SLOT && state->entries[slot].revision == event->revision &&
        state->entries[slot].channel == event->channel) {
        state->entries[slot].fired = SCHEDULE_FIRED;
        state->entries[slot].missed = 0u;
    }
    refresh_wake(state);
}

static bool was_planned_for(const schedule_entry *entry, const editorial_pub_live *event) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || entry->channel != event->channel) return false;
    if (entry->fired == SCHEDULE_FIRED && entry->missed == 0) return false;
    return publications_key(entry->post_id, entry->revision, entry->channel, pub_id) && memcmp(pub_id, event->pub_id, EDITORIAL_ID_BYTES) == 0;
}

void schedule_state_on_pub_live(void *raw_state, const ev_head *head, const editorial_pub_live *event) {
    schedule_state *state = raw_state;
    const uint32_t count = schedule_safe_post_count(state);
    (void)head;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!was_planned_for(&state->entries[slot], event)) continue;
        state->entries[slot].fired = SCHEDULE_FIRED;
        state->entries[slot].missed = 0u;
        refresh_wake(state);
        return;
    }
}

static bool valid_channel_scalars(uint8_t channel, uint8_t mode, uint8_t enabled, uint8_t lang_count) {
    if (channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return false;
    if (mode < EDITORIAL_MODE_API || mode > EDITORIAL_MODE_DESK) return false;
    return enabled <= 1u && lang_count >= 1u && lang_count <= EDITORIAL_LANGS_MAX;
}

static bool valid_channel_name(uint8_t name_bytes, uint32_t tail_len) {
    return name_bytes >= 1u && name_bytes <= EDITORIAL_CHANNEL_NAME_MAX && tail_len == name_bytes;
}

static void keep_back_the_due(schedule_state *state, uint8_t channel, const posting_channel_mode_change *change) {
    const uint32_t count = schedule_safe_post_count(state);
    for (uint32_t slot = 0; slot < count; slot++) {
        schedule_entry *entry = &state->entries[slot];
        if (entry->channel != channel || !schedule_entry_waiting(entry)) continue;
        if (posting_channel_mode_keeps_back(change, entry->due_utc)) entry->fired = SCHEDULE_KEPT_BACK;
    }
}

static void schedule_set_mode(schedule_state *state, const ev_head *head, uint8_t channel, uint8_t said) {
    posting_channel_mode_change change = {.was = schedule_channel_mode(state, channel)};
    state->channels[channel - 1u].mode_said = said;
    if (!ev_time_known(head)) return;
    change.now = schedule_channel_mode(state, channel);
    change.now_utc = schedule_time_us_to_utc(head->time_us);
    keep_back_the_due(state, channel, &change);
}

void schedule_state_on_channel_set(void *raw_state, const ev_head *head, const editorial_channel_set *event,
                                   ev_bytes tail) {
    schedule_state *state = raw_state;
    if (state == NULL || event == NULL) return;
    if (!valid_channel_scalars(event->channel, event->mode, event->enabled, event->lang_count) ||
        !valid_channel_name(event->name_bytes, tail.len) ||
        !schedule_is_zero(event->reserved, sizeof event->reserved)) {
        schedule_bump(&state->unapplied);
        return;
    }
    schedule_set_mode(state, head, event->channel, posting_channel_mode_by_setting(state->channels[event->channel - 1u].mode_said, event->mode));
}

void schedule_state_on_channel_desc(void *raw_state, const ev_head *head, const editorial_channel_desc *event,
                                    ev_bytes tail) {
    schedule_state *state = raw_state;
    if (state == NULL || event == NULL) return;
    if (!valid_channel_scalars(event->channel, event->mode, event->enabled, event->lang_count) ||
        !valid_channel_name(event->name_bytes, tail.len) ||
        !schedule_is_zero(event->reserved, sizeof event->reserved)) {
        schedule_bump(&state->unapplied);
        return;
    }
    schedule_set_mode(state, head, event->channel, posting_channel_mode_by_descriptor(state->channels[event->channel - 1u].mode_said, event->mode));
}

void schedule_state_on_post_missed(void *raw_state, const ev_head *head, const editorial_post_missed *event) {
    schedule_state *state = raw_state;
    schedule_missed_item item;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (schedule_is_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0 ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !schedule_is_zero(event->reserved, sizeof event->reserved)) {
        schedule_bump(&state->unapplied);
        return;
    }
    memset(&item, 0, sizeof item);
    memcpy(item.post_id, event->post_id, EDITORIAL_ID_BYTES);
    item.due_utc = event->due_utc;
    item.revision = event->revision;
    item.channel = event->channel;
    if (!schedule_mark_missed(state, &item)) schedule_bump(&state->unapplied);
}

void schedule_state_on_missed_limit_set(void *raw_state, const ev_head *head,
                                        const editorial_missed_limit_set *event) {
    schedule_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!schedule_is_zero(event->reserved, sizeof event->reserved) ||
        !schedule_set_missed_limit(state, event->limit_s)) {
        schedule_bump(&state->unapplied);
    }
}
