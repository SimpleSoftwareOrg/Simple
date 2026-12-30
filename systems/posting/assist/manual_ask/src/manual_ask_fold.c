#include <string.h>

#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

void manual_ask_init(manual_ask_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

static void manual_ask_bump_unapplied(manual_ask_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static uint32_t manual_ask_find_editor(const manual_ask_state *state, uint32_t person) {
    for (uint32_t idx = 0u; idx < MANUAL_ASK_EDITORS_CAP; idx++) {
        if (state->editors[idx].used != 0u && state->editors[idx].person == person) return idx;
    }
    return MANUAL_ASK_NO_SLOT;
}

static uint32_t manual_ask_free_editor(const manual_ask_state *state) {
    for (uint32_t idx = 0u; idx < MANUAL_ASK_EDITORS_CAP; idx++) {
        if (state->editors[idx].used == 0u) return idx;
    }
    return MANUAL_ASK_NO_SLOT;
}

static void manual_ask_apply_editor(manual_ask_state *state, uint32_t person, uint8_t role) {
    uint32_t slot = manual_ask_find_editor(state, person);
    if (slot != MANUAL_ASK_NO_SLOT) {
        if (role != POSTING_ROLE_NONE) { state->editors[slot].role = role; return; }
        state->editors[slot] = (manual_ask_editor){0};
        if (state->editor_count > 0u) state->editor_count -= 1u;
        return;
    }
    if (role == POSTING_ROLE_NONE) return;
    slot = manual_ask_free_editor(state);
    if (slot == MANUAL_ASK_NO_SLOT) { manual_ask_bump_unapplied(state); return; }
    state->editors[slot] = (manual_ask_editor){.person = person, .role = role, .used = 1u};
    state->editor_count += 1u;
}

void manual_ask_state_on_editor_set(void *raw_state, const ev_head *head,
                                    const editorial_posting_editor_set *event) {
    manual_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->person == 0u || event->role > POSTING_ROLE_EDITOR ||
        !manual_ask_all_zero(event->reserved, sizeof event->reserved)) {
        manual_ask_bump_unapplied(state);
        return;
    }
    manual_ask_apply_editor(state, event->person, event->role);
}

static uint32_t manual_ask_find_approver(const manual_ask_state *state, uint32_t person) {
    for (uint32_t idx = 0u; idx < MANUAL_ASK_APPROVERS_CAP; idx++) {
        if (state->approvers[idx].used != 0u && state->approvers[idx].person == person) return idx;
    }
    return MANUAL_ASK_NO_SLOT;
}

static uint32_t manual_ask_free_approver(const manual_ask_state *state) {
    for (uint32_t idx = 0u; idx < MANUAL_ASK_APPROVERS_CAP; idx++) {
        if (state->approvers[idx].used == 0u) return idx;
    }
    return MANUAL_ASK_NO_SLOT;
}

static void manual_ask_apply_approver(manual_ask_state *state, uint32_t person, uint8_t enabled) {
    uint32_t slot = manual_ask_find_approver(state, person);
    if (slot != MANUAL_ASK_NO_SLOT && enabled == 0u) {
        state->approvers[slot] = (manual_ask_approver){0};
        if (state->approver_count > 0u) state->approver_count -= 1u;
        return;
    }
    if (slot != MANUAL_ASK_NO_SLOT || enabled == 0u) return;
    slot = manual_ask_free_approver(state);
    if (slot == MANUAL_ASK_NO_SLOT) { manual_ask_bump_unapplied(state); return; }
    state->approvers[slot] = (manual_ask_approver){.person = person, .enabled = 1u, .used = 1u};
    state->approver_count += 1u;
}

void manual_ask_state_on_approver_set(void *raw_state, const ev_head *head,
                                      const editorial_posting_approver_set *event) {
    manual_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->person == 0u || event->enabled > 1u ||
        !manual_ask_all_zero(event->reserved, sizeof event->reserved)) {
        manual_ask_bump_unapplied(state);
        return;
    }
    manual_ask_apply_approver(state, event->person, event->enabled);
}

static bool manual_ask_names_site(uint8_t channel, uint8_t name_bytes, ev_bytes tail) {
    if (channel == 0u || channel > ASSIST_CHANNELS_MAX) return false;
    return name_bytes != 0u && name_bytes <= MANUAL_ASK_SITE_NAME_MAX && tail.len == name_bytes && tail.bytes != NULL;
}

static void manual_ask_store_site(manual_ask_state *state, uint8_t channel, uint8_t name_bytes, ev_bytes tail) {
    manual_ask_site *site = &state->sites[channel - 1u];
    memset(site->name, 0, sizeof site->name);
    site->len = name_bytes;
    site->used = 1u;
    memcpy(site->name, tail.bytes, name_bytes);
}

void manual_ask_state_on_chan_set(void *raw_state, const ev_head *head,
                                  const editorial_channel_set *event, ev_bytes tail) {
    manual_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!manual_ask_names_site(event->channel, event->name_bytes, tail)) {
        manual_ask_bump_unapplied(state);
        return;
    }
    manual_ask_store_site(state, event->channel, event->name_bytes, tail);
}

void manual_ask_state_on_chan_desc(void *raw_state, const ev_head *head,
                                   const editorial_channel_desc *event, ev_bytes tail) {
    manual_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!manual_ask_names_site(event->channel, event->name_bytes, tail)) {
        manual_ask_bump_unapplied(state);
        return;
    }
    manual_ask_store_site(state, event->channel, event->name_bytes, tail);
    state->sites[event->channel - 1u].title_max_chars = event->title_max_chars;
    state->sites[event->channel - 1u].text_max_chars = event->text_max_chars;
}

static bool manual_ask_audit_valid(const assist_manual_audited *event) {
    if (event->action > ASSIST_MANUAL_ACTION_UNKNOWN || event->caller > CALL_CALLER_MAX) return false;
    if (event->outcome < ASSIST_AUDIT_ALLOWED || event->outcome > ASSIST_AUDIT_INVALID) return false;
    return event->reason <= ASSIST_AUDIT_REASON_MAX;
}

void manual_ask_state_on_audited(void *raw_state, const ev_head *head, const assist_manual_audited *event) {
    manual_ask_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!manual_ask_audit_valid(event)) { manual_ask_bump_unapplied(state); return; }
    slot = state->audit_head % MANUAL_ASK_AUDIT_CAP;
    state->audits[slot] = *event;
    state->audit_head = (slot + 1u) % MANUAL_ASK_AUDIT_CAP;
    if (state->audit_count < MANUAL_ASK_AUDIT_CAP) state->audit_count += 1u;
    if (state->audit_total < UINT32_MAX) state->audit_total += 1u;
}

static bool manual_ask_fold_access(manual_ask_state *state, const ev_head *head, const void *bytes) {
    if (head->kind == EDITORIAL_POSTING_EDITOR_SET && head->len == sizeof(editorial_posting_editor_set)) {
        editorial_posting_editor_set event; memcpy(&event, bytes, sizeof event);
        manual_ask_state_on_editor_set(state, head, &event); return true;
    }
    if (head->kind == EDITORIAL_POSTING_APPROVER_SET && head->len == sizeof(editorial_posting_approver_set)) {
        editorial_posting_approver_set event; memcpy(&event, bytes, sizeof event);
        manual_ask_state_on_approver_set(state, head, &event); return true;
    }
    if (head->kind == ASSIST_MANUAL_AUDITED && head->len == sizeof(assist_manual_audited)) {
        assist_manual_audited event; memcpy(&event, bytes, sizeof event);
        manual_ask_state_on_audited(state, head, &event); return true;
    }
    return false;
}

static bool manual_ask_fold_site(manual_ask_state *state, const ev_head *head, const unsigned char *bytes) {
    uint32_t fixed;
    if (head->kind == EDITORIAL_CHANNEL_SET && head->len >= sizeof(editorial_channel_set) &&
        head->len <= sizeof(editorial_channel_set) + MANUAL_ASK_SITE_NAME_MAX) {
        editorial_channel_set event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        manual_ask_state_on_chan_set(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
        return true;
    }
    if (head->kind == EDITORIAL_CHANNEL_DESC && head->len >= sizeof(editorial_channel_desc) &&
        head->len <= sizeof(editorial_channel_desc) + MANUAL_ASK_SITE_NAME_MAX) {
        editorial_channel_desc event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        manual_ask_state_on_chan_desc(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
        return true;
    }
    return false;
}

bool manual_ask_fold(manual_ask_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL || (head->len > 0u && bytes == NULL)) return false;
    if (manual_ask_fold_access(state, head, bytes) || manual_ask_fold_site(state, head, bytes)) return true;
    manual_ask_bump_unapplied(state);
    return false;
}

uint8_t manual_ask_role_of(const manual_ask_state *state, uint32_t person) {
    uint32_t slot;
    if (state == NULL || person == 0u) return POSTING_ROLE_NONE;
    slot = manual_ask_find_editor(state, person);
    if (slot == MANUAL_ASK_NO_SLOT) return POSTING_ROLE_NONE;
    return state->editors[slot].role <= POSTING_ROLE_EDITOR ? state->editors[slot].role : POSTING_ROLE_NONE;
}

bool manual_ask_is_approver(const manual_ask_state *state, uint32_t person) {
    uint32_t slot;
    if (state == NULL || person == 0u) return false;
    slot = manual_ask_find_approver(state, person);
    return slot != MANUAL_ASK_NO_SLOT && state->approvers[slot].enabled == 1u;
}

uint32_t manual_ask_audit_total(const manual_ask_state *state) {
    return state == NULL ? 0u : state->audit_total;
}

const assist_manual_audited *manual_ask_audit_last(const manual_ask_state *state) {
    uint32_t slot;
    if (state == NULL || state->audit_count == 0u) return NULL;
    slot = (state->audit_head + MANUAL_ASK_AUDIT_CAP - 1u) % MANUAL_ASK_AUDIT_CAP;
    return &state->audits[slot];
}

uint32_t manual_ask_unapplied_count(const manual_ask_state *state) {
    return state == NULL ? 0u : state->unapplied;
}
