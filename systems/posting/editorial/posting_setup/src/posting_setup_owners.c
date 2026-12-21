#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static void posting_setup_bump_unapplied(posting_setup_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static posting_setup_person *posting_setup_slot(posting_setup_state *state, uint32_t person) {
    if (person == 0u || person > POSTING_SETUP_PEOPLE_CAP) return NULL;
    state->people[person - 1u].number = person;
    return &state->people[person - 1u];
}

static bool posting_setup_text_fits(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > POSTING_SETUP_EMAIL_MAX || second > POSTING_SETUP_EMAIL_MAX) return false;
    if (tail.bytes == NULL && tail.len != 0u) return false;
    return tail.len == first + second;
}

static bool posting_setup_newest(posting_setup_person *record, uint8_t part, int64_t *kept_us, int64_t time_us) {
    if ((record->held & part) != 0u && time_us < *kept_us) return false;
    record->held |= part;
    *kept_us = time_us;
    return true;
}

static void posting_setup_store_email(posting_setup_person *record, int64_t time_us,
                                      const unsigned char *bytes, uint32_t count) {
    uint8_t len = 0u;
    if (!posting_setup_newest(record, POSTING_SETUP_HAS_EMAIL, &record->email_us, time_us)) return;
    memset(record->email, 0, POSTING_SETUP_EMAIL_MAX);
    if (count > 0u) memcpy(record->email, bytes, count);
    (void)posting_setup_narrow_u8(count, &len);
    record->email_bytes = len;
}

static void posting_setup_store_active(posting_setup_person *record, int64_t time_us, uint8_t active) {
    if (posting_setup_newest(record, POSTING_SETUP_HAS_ACTIVE, &record->active_us, time_us)) {
        record->active = active;
    }
}

void posting_setup_owners_on_added(void *raw_state, const ev_head *head, const people_added *event, ev_bytes tail) {
    posting_setup_state *state = raw_state;
    posting_setup_person *record;
    if (state == NULL || head == NULL || event == NULL) return;
    if (event->person == 0u || event->person > POSTING_SETUP_PEOPLE_CAP ||
        !posting_setup_text_fits(tail, event->name_bytes, event->email_bytes)) {
        posting_setup_bump_unapplied(state);
        return;
    }
    record = posting_setup_slot(state, event->person);
    posting_setup_store_active(record, head->time_us, 1u);
    posting_setup_store_email(record, head->time_us, tail.bytes + event->name_bytes, event->email_bytes);
}

void posting_setup_owners_on_email_set(void *raw_state, const ev_head *head,
                                       const people_email_set *event, ev_bytes tail) {
    posting_setup_state *state = raw_state;
    if (state == NULL || head == NULL || event == NULL) return;
    if (event->person == 0u || event->person > POSTING_SETUP_PEOPLE_CAP ||
        !posting_setup_text_fits(tail, 0u, event->email_bytes)) {
        posting_setup_bump_unapplied(state);
        return;
    }
    posting_setup_store_email(posting_setup_slot(state, event->person), head->time_us, tail.bytes, event->email_bytes);
}

void posting_setup_owners_on_removed(void *raw_state, const ev_head *head, const people_removed *event) {
    posting_setup_state *state = raw_state;
    posting_setup_person *record;
    if (state == NULL || head == NULL || event == NULL) return;
    record = posting_setup_slot(state, event->person);
    if (record == NULL) { posting_setup_bump_unapplied(state); return; }
    posting_setup_store_active(record, head->time_us, 0u);
}

static bool posting_setup_owner_len_ok(uint8_t count, const uint8_t *lens, uint32_t idx) {
    if (idx < count) return lens[idx] >= POSTING_SETUP_OWNER_EMAIL_MIN && lens[idx] <= POSTING_SETUP_EMAIL_MAX;
    return lens[idx] == 0u;
}

static bool posting_setup_owners_valid(const people_owners_seeded *event, const uint8_t *lens, ev_bytes tail) {
    uint32_t sum = 0u;
    if (event->count > POSTING_SETUP_OWNERS_CAP || (tail.bytes == NULL && tail.len != 0u)) return false;
    if (!posting_setup_all_zero(event->reserved, sizeof event->reserved)) return false;
    for (uint32_t idx = 0u; idx < POSTING_SETUP_OWNERS_CAP; idx++) {
        if (!posting_setup_owner_len_ok(event->count, lens, idx)) return false;
        sum += lens[idx];
    }
    return sum == tail.len;
}

static void posting_setup_replace_owners(posting_setup_state *state, const uint8_t *lens,
                                         uint8_t count, ev_bytes tail) {
    uint32_t place = 0u;
    memset(state->owner_emails, 0, sizeof state->owner_emails);
    memset(state->owner_bytes, 0, sizeof state->owner_bytes);
    state->owner_count = count;
    for (uint32_t idx = 0u; idx < count && idx < POSTING_SETUP_OWNERS_CAP; idx++) {
        state->owner_bytes[idx] = lens[idx];
        memcpy(state->owner_emails + (size_t)idx * POSTING_SETUP_EMAIL_MAX, tail.bytes + place, lens[idx]);
        place += lens[idx];
    }
}

void posting_setup_owners_on_owners_seeded(void *raw_state, const ev_head *head,
                                           const people_owners_seeded *event, ev_bytes tail) {
    posting_setup_state *state = raw_state;
    uint8_t lens[POSTING_SETUP_OWNERS_CAP];
    if (state == NULL || head == NULL || event == NULL) return;
    lens[0] = event->email_1_bytes;
    lens[1] = event->email_2_bytes;
    lens[2] = event->email_3_bytes;
    lens[3] = event->email_4_bytes;
    if (!posting_setup_owners_valid(event, lens, tail)) { posting_setup_bump_unapplied(state); return; }
    if (state->owners_held != 0u && head->time_us < state->owners_us) return;
    state->owners_held = 1u;
    state->owners_us = head->time_us;
    posting_setup_replace_owners(state, lens, event->count, tail);
}

static bool posting_setup_audit_valid(const editorial_setup_audited *event) {
    if (event->action > CALL_TOOL_MAX || event->caller > CALL_CALLER_LOGGED) return false;
    if (event->setting_kind > EDITORIAL_SETUP_SETTING_MAX) return false;
    if (event->outcome < EDITORIAL_SETUP_OUTCOME_ALLOWED || event->outcome > EDITORIAL_SETUP_OUTCOME_INVALID) {
        return false;
    }
    return event->reason <= POSTING_REASON_MAX && posting_setup_all_zero(event->reserved, sizeof event->reserved);
}

void posting_setup_owners_on_audited(void *raw_state, const ev_head *head, const editorial_setup_audited *event) {
    posting_setup_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!posting_setup_audit_valid(event)) { posting_setup_bump_unapplied(state); return; }
    slot = state->audit_head % POSTING_SETUP_AUDIT_CAP;
    state->audits[slot] = *event;
    state->audit_head = (slot + 1u) % POSTING_SETUP_AUDIT_CAP;
    if (state->audit_count < POSTING_SETUP_AUDIT_CAP) state->audit_count += 1u;
    if (state->audit_total < UINT32_MAX) state->audit_total += 1u;
}

static unsigned char posting_setup_lower_byte(const char *text, size_t pos) {
    unsigned char byte = 0u;
    memcpy(&byte, text + pos, 1u);
    if (byte >= 'A' && byte <= 'Z') {
        uint32_t lowered = (uint32_t)byte + 32u;
        memcpy(&byte, &lowered, 1u);
    }
    return byte;
}

static bool posting_setup_same_email(const char *left, uint32_t left_len, const char *right, uint32_t right_len) {
    if (left_len != right_len || left_len < POSTING_SETUP_OWNER_EMAIL_MIN || left_len > POSTING_SETUP_EMAIL_MAX) {
        return false;
    }
    for (size_t pos = 0u; pos < left_len; pos++) {
        if (posting_setup_lower_byte(left, pos) != posting_setup_lower_byte(right, pos)) return false;
    }
    return true;
}

static bool posting_setup_matches_seeded(const posting_setup_state *state, const posting_setup_person *person) {
    for (uint32_t idx = 0u; idx < state->owner_count && idx < POSTING_SETUP_OWNERS_CAP; idx++) {
        const char *owner = state->owner_emails + (size_t)idx * POSTING_SETUP_EMAIL_MAX;
        if (posting_setup_same_email(owner, state->owner_bytes[idx], person->email, person->email_bytes)) return true;
    }
    return false;
}

bool posting_setup_is_owner(const posting_setup_state *state, const call_ticket *ticket) {
    const posting_setup_person *person;
    if (state == NULL || ticket == NULL || ticket->caller != CALL_CALLER_PERSON) return false;
    if (ticket->person == 0u || ticket->person > POSTING_SETUP_PEOPLE_CAP) return false;
    person = &state->people[ticket->person - 1u];
    return person->number == ticket->person && person->active == 1u && posting_setup_matches_seeded(state, person);
}

static bool posting_setup_fold_seeded(posting_setup_state *state, const ev_head *head, const unsigned char *bytes) {
    people_owners_seeded item;
    uint32_t fixed = 0u;
    if (head->kind != POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED || head->len < sizeof item) return false;
    (void)posting_setup_narrow_u32(sizeof item, &fixed);
    memcpy(&item, bytes, sizeof item);
    posting_setup_owners_on_owners_seeded(state, head, &item, (ev_bytes){bytes + fixed, head->len - fixed, 0u});
    return true;
}

static bool posting_setup_fold_tailed(posting_setup_state *state, const ev_head *head, const unsigned char *bytes) {
    uint32_t fixed = 0u;
    if (head->kind == POSTING_FOREIGN_PEOPLE_ADDED && head->len >= sizeof(people_added)) {
        people_added item;
        (void)posting_setup_narrow_u32(sizeof item, &fixed);
        memcpy(&item, bytes, sizeof item);
        posting_setup_owners_on_added(state, head, &item, (ev_bytes){bytes + fixed, head->len - fixed, 0u});
        return true;
    }
    if (head->kind == POSTING_FOREIGN_PEOPLE_EMAIL_SET && head->len >= sizeof(people_email_set)) {
        people_email_set item;
        (void)posting_setup_narrow_u32(sizeof item, &fixed);
        memcpy(&item, bytes, sizeof item);
        posting_setup_owners_on_email_set(state, head, &item, (ev_bytes){bytes + fixed, head->len - fixed, 0u});
        return true;
    }
    return posting_setup_fold_seeded(state, head, bytes);
}

bool posting_setup_fold(posting_setup_state *state, const ev_head *head, const void *payload) {
    if (state == NULL || head == NULL || (head->len > 0u && payload == NULL)) return false;
    if (posting_setup_fold_tailed(state, head, payload)) return true;
    if (head->kind == POSTING_FOREIGN_PEOPLE_REMOVED && head->len == sizeof(people_removed)) {
        people_removed item;
        memcpy(&item, payload, sizeof item);
        posting_setup_owners_on_removed(state, head, &item);
        return true;
    }
    if (head->kind == EDITORIAL_SETUP_AUDITED && head->len == sizeof(editorial_setup_audited)) {
        editorial_setup_audited item;
        memcpy(&item, payload, sizeof item);
        posting_setup_owners_on_audited(state, head, &item);
        return true;
    }
    posting_setup_bump_unapplied(state);
    return false;
}

uint32_t posting_setup_audit_total(const posting_setup_state *state) {
    return state == NULL ? 0u : state->audit_total;
}

const editorial_setup_audited *posting_setup_audit_last(const posting_setup_state *state) {
    uint32_t slot;
    if (state == NULL || state->audit_count == 0u) return NULL;
    slot = (state->audit_head + POSTING_SETUP_AUDIT_CAP - 1u) % POSTING_SETUP_AUDIT_CAP;
    return &state->audits[slot];
}

uint32_t posting_setup_owner_count(const posting_setup_state *state) {
    if (state == NULL) return 0u;
    return state->owner_count <= POSTING_SETUP_OWNERS_CAP ? state->owner_count : POSTING_SETUP_OWNERS_CAP;
}

uint32_t posting_setup_unapplied_count(const posting_setup_state *state) {
    return state == NULL ? 0u : state->unapplied;
}
