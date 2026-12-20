#include <string.h>

#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

static void inbox_view_access_bump(inbox_view_access_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1U;
}

static void inbox_view_access_recount(inbox_view_access_book *state) {
    uint32_t grants = 0;
    uint32_t erased = 0;
    for (uint32_t index = 0; index < INBOX_VIEW_GRANTS_CAP; index++) {
        if (state->grants[index].used != 0U) grants += 1U;
    }
    for (uint32_t index = 0; index < INBOX_VIEW_ERASED_CAP; index++) {
        if (state->erased[index].used != 0U) erased += 1U;
    }
    state->grant_count = grants;
    state->erased_count = erased;
}

static uint32_t inbox_view_find_grant(const inbox_view_access_book *state, uint32_t person,
                                      const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < INBOX_VIEW_GRANTS_CAP; index++) {
        const inbox_view_grant *slot = &state->grants[index];
        if (slot->used == 0U || slot->person != person) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return index;
    }
    return INBOX_VIEW_GRANTS_CAP;
}

static uint32_t inbox_view_free_grant(const inbox_view_access_book *state) {
    for (uint32_t index = 0; index < INBOX_VIEW_GRANTS_CAP; index++) {
        if (state->grants[index].used == 0U) return index;
    }
    return INBOX_VIEW_GRANTS_CAP;
}

static bool inbox_view_access_event_ok(const mail_access_set *event) {
    if (event->person == 0U || event->enabled > 1U || event->end_utc < 0) return false;
    return inbox_view_all_zero(event->reserved, sizeof event->reserved);
}

static void inbox_view_store_grant(inbox_view_access_book *state, uint32_t slot,
                                   const mail_access_set *event) {
    memcpy(state->grants[slot].thread_id, event->thread_id, MAIL_ID_BYTES);
    state->grants[slot].end_utc = event->end_utc;
    state->grants[slot].person = event->person;
    state->grants[slot].enabled = 1U;
    state->grants[slot].used = 1U;
    inbox_view_access_recount(state);
}

void inbox_view_access_book_on_access_set(inbox_view_access_book *state, const ev_head *head,
                                          const mail_access_set *event) {
    uint32_t slot;
    (void)head;
    if (!inbox_view_access_event_ok(event)) {
        inbox_view_access_bump(state);
        return;
    }
    slot = inbox_view_find_grant(state, event->person, event->thread_id);
    if (event->enabled == 0U) {
        if (slot < INBOX_VIEW_GRANTS_CAP) memset(&state->grants[slot], 0, sizeof state->grants[slot]);
        inbox_view_access_recount(state);
        return;
    }
    if (slot >= INBOX_VIEW_GRANTS_CAP) slot = inbox_view_free_grant(state);
    if (slot >= INBOX_VIEW_GRANTS_CAP) inbox_view_access_bump(state);
    else inbox_view_store_grant(state, slot, event);
}

static bool inbox_view_erased_event_ok(const mail_thread_erased *event) {
    if (event->person == 0U || event->erased_utc < 0) return false;
    if (inbox_view_all_zero(event->thread_id, MAIL_ID_BYTES)) return false;
    return inbox_view_all_zero(event->reserved, sizeof event->reserved);
}

static uint32_t inbox_view_find_erased_slot(const inbox_view_access_book *state,
                                            const uint8_t thread_id[MAIL_ID_BYTES], bool *exists) {
    uint32_t free_slot = INBOX_VIEW_ERASED_CAP;
    *exists = false;
    for (uint32_t index = 0; index < INBOX_VIEW_ERASED_CAP; index++) {
        const inbox_view_erased *slot = &state->erased[index];
        if (slot->used != 0U && memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) {
            *exists = true;
            return index;
        }
        if (slot->used == 0U && free_slot == INBOX_VIEW_ERASED_CAP) free_slot = index;
    }
    return free_slot;
}

void inbox_view_access_book_on_thread_erased(inbox_view_access_book *state, const ev_head *head,
                                             const mail_thread_erased *event) {
    bool exists = false;
    uint32_t slot;
    (void)head;
    if (!inbox_view_erased_event_ok(event)) {
        inbox_view_access_bump(state);
        return;
    }
    slot = inbox_view_find_erased_slot(state, event->thread_id, &exists);
    if (exists) return;
    if (slot >= INBOX_VIEW_ERASED_CAP) {
        inbox_view_access_bump(state);
        return;
    }
    memcpy(state->erased[slot].thread_id, event->thread_id, MAIL_ID_BYTES);
    state->erased[slot].erased_utc = event->erased_utc;
    state->erased[slot].person = event->person;
    state->erased[slot].used = 1U;
    inbox_view_access_recount(state);
}

static bool inbox_view_grant_live(const inbox_view_grant *grant, uint32_t person, int64_t now_utc) {
    if (grant->used == 0U || grant->enabled == 0U || grant->person != person) return false;
    if (grant->end_utc > 0 && now_utc > grant->end_utc) return false;
    return true;
}

bool inbox_view_has_grant(const inbox_view_access_book *access, uint32_t person,
                          const uint8_t thread_id[MAIL_ID_BYTES], int64_t now_utc) {
    if (access == NULL || person == 0U) return false;
    for (uint32_t index = 0; index < INBOX_VIEW_GRANTS_CAP; index++) {
        const inbox_view_grant *grant = &access->grants[index];
        if (!inbox_view_grant_live(grant, person, now_utc)) continue;
        if (thread_id == NULL) return true;
        if (inbox_view_all_zero(grant->thread_id, MAIL_ID_BYTES)) return true;
        if (memcmp(grant->thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool inbox_view_thread_erased(const inbox_view_access_book *access, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (access == NULL || thread_id == NULL) return false;
    for (uint32_t index = 0; index < INBOX_VIEW_ERASED_CAP; index++) {
        const inbox_view_erased *slot = &access->erased[index];
        if (slot->used == 0U) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool inbox_view_thread_expired(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t total = 0;
    uint32_t removed = 0;
    if (messages == NULL || thread_id == NULL) return false;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        total += 1U;
        if (slot->state == MAIL_STATE_REMOVED) removed += 1U;
    }
    return total > 0U && removed == total;
}

static bool inbox_view_thread_exists(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (messages == NULL || thread_id == NULL) return false;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool inbox_view_verdict_caller_ok(const inbox_view_verdict_query *query) {
    if (query == NULL || query->messages == NULL || query->access == NULL) return false;
    if (query->caller == NULL || query->thread_id == NULL) return false;
    if (query->caller->caller_class != CALL_CALLER_PERSON || !query->caller->active) return false;
    if (query->caller->person == 0U) return false;
    if (query->caller->role == INBOX_VIEW_ROLE_OWNER) return true;
    return inbox_view_has_grant(query->access, query->caller->person, query->thread_id, query->now_utc);
}

uint8_t inbox_view_thread_verdict_at(const inbox_view_verdict_query *query) {
    if (!inbox_view_verdict_caller_ok(query)) return INBOX_VIEW_VISIBLE_REFUSED;
    if (inbox_view_thread_erased(query->access, query->thread_id)) return INBOX_VIEW_VISIBLE_NOT_FOUND;
    if (!inbox_view_thread_exists(query->messages, query->thread_id)) return INBOX_VIEW_VISIBLE_NOT_FOUND;
    if (inbox_view_thread_expired(query->messages, query->thread_id)) return INBOX_VIEW_VISIBLE_NOT_FOUND;
    return INBOX_VIEW_VISIBLE_ALLOWED;
}

uint8_t inbox_view_thread_verdict(const mail_messages_book *messages, const inbox_view_access_book *access,
                                  const inbox_view_caller *caller, const uint8_t thread_id[MAIL_ID_BYTES]) {
    inbox_view_verdict_query query = {.messages = messages, .access = access, .caller = caller,
                                      .thread_id = thread_id, .now_utc = 0};
    return inbox_view_thread_verdict_at(&query);
}

static void inbox_view_note_waiting_slot(const mail_message_slot *slot, inbox_view_wait_span *span) {
    if (span->count == 0U || slot->received_utc < span->oldest_utc) span->oldest_utc = slot->received_utc;
    if (span->count == 0U || slot->received_utc > span->newest_utc) span->newest_utc = slot->received_utc;
    span->count += 1U;
}

bool inbox_view_thread_waiting(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES],
                               inbox_view_wait_span *span) {
    inbox_view_wait_span found = {0};
    if (messages == NULL || thread_id == NULL) return false;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state != MAIL_STATE_NEW && slot->state != MAIL_STATE_SEEN) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        inbox_view_note_waiting_slot(slot, &found);
    }
    if (found.count == 0U) return false;
    if (span != NULL) *span = found;
    return true;
}
