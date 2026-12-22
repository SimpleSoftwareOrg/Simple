#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

static void chan_setup_bump_unapplied(chan_setup_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static chan_setup_person *chan_setup_slot(chan_setup_state *state, uint32_t person) {
    if (person == 0u || person > CHAN_SETUP_PEOPLE_CAP) return NULL;
    state->people[person - 1u].number = person;
    return &state->people[person - 1u];
}

static bool chan_setup_text_fits(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > CHAN_SETUP_EMAIL_MAX || second > CHAN_SETUP_EMAIL_MAX) return false;
    if (tail.bytes == NULL && tail.len != 0u) return false;
    return tail.len == first + second;
}

static bool chan_setup_newest(chan_setup_person *record, uint8_t part, uint64_t *kept_seq, uint64_t seq) {
    if ((record->held & part) != 0u && seq < *kept_seq) return false;
    record->held |= part;
    *kept_seq = seq;
    return true;
}

static void chan_setup_store_email(chan_setup_person *record, uint64_t seq,
                                   const unsigned char *bytes, uint32_t count) {
    uint8_t len = 0u;
    if (!chan_setup_newest(record, CHAN_SETUP_HAS_EMAIL, &record->email_seq, seq)) return;
    memset(record->email, 0, CHAN_SETUP_EMAIL_MAX);
    if (count > 0u) memcpy(record->email, bytes, count);
    (void)chan_setup_narrow_u8(count, &len);
    record->email_bytes = len;
}

static void chan_setup_store_active(chan_setup_person *record, uint64_t seq, uint8_t active) {
    if (chan_setup_newest(record, CHAN_SETUP_HAS_ACTIVE, &record->active_seq, seq)) {
        record->active = active;
    }
}

void chan_setup_owners_on_added(void *raw_state, const ev_head *head, const people_added *event, ev_bytes tail) {
    chan_setup_state *state = raw_state;
    chan_setup_person *record;
    if (state == NULL || head == NULL || event == NULL) return;
    if (event->person == 0u || event->person > CHAN_SETUP_PEOPLE_CAP ||
        !chan_setup_text_fits(tail, event->name_bytes, event->email_bytes)) {
        chan_setup_bump_unapplied(state);
        return;
    }
    record = chan_setup_slot(state, event->person);
    chan_setup_store_active(record, ev_source_seq(head), 1u);
    chan_setup_store_email(record, ev_source_seq(head), tail.bytes + event->name_bytes, event->email_bytes);
}

void chan_setup_owners_on_email_set(void *raw_state, const ev_head *head,
                                    const people_email_set *event, ev_bytes tail) {
    chan_setup_state *state = raw_state;
    if (state == NULL || head == NULL || event == NULL) return;
    if (event->person == 0u || event->person > CHAN_SETUP_PEOPLE_CAP ||
        !chan_setup_text_fits(tail, 0u, event->email_bytes)) {
        chan_setup_bump_unapplied(state);
        return;
    }
    chan_setup_store_email(chan_setup_slot(state, event->person), ev_source_seq(head), tail.bytes, event->email_bytes);
}

void chan_setup_owners_on_removed(void *raw_state, const ev_head *head, const people_removed *event) {
    chan_setup_state *state = raw_state;
    chan_setup_person *record;
    if (state == NULL || head == NULL || event == NULL) return;
    record = chan_setup_slot(state, event->person);
    if (record == NULL) { chan_setup_bump_unapplied(state); return; }
    chan_setup_store_active(record, ev_source_seq(head), 0u);
}

static bool chan_setup_owner_len_ok(uint8_t count, const uint8_t *lens, uint32_t idx) {
    if (idx < count) return lens[idx] >= CHAN_SETUP_OWNER_EMAIL_MIN && lens[idx] <= CHAN_SETUP_EMAIL_MAX;
    return lens[idx] == 0u;
}

static bool chan_setup_owners_valid(const people_owners_seeded *event, const uint8_t *lens, ev_bytes tail) {
    uint32_t sum = 0u;
    if (event->count > CHAN_SETUP_OWNERS_CAP || (tail.bytes == NULL && tail.len != 0u)) return false;
    if (!chan_setup_all_zero(event->reserved, sizeof event->reserved)) return false;
    for (uint32_t idx = 0u; idx < CHAN_SETUP_OWNERS_CAP; idx++) {
        if (!chan_setup_owner_len_ok(event->count, lens, idx)) return false;
        sum += lens[idx];
    }
    return sum == tail.len;
}

static void chan_setup_replace_owners(chan_setup_state *state, const uint8_t *lens,
                                      uint8_t count, ev_bytes tail) {
    uint32_t place = 0u;
    memset(state->owner_emails, 0, sizeof state->owner_emails);
    memset(state->owner_bytes, 0, sizeof state->owner_bytes);
    state->owner_count = count;
    for (uint32_t idx = 0u; idx < count && idx < CHAN_SETUP_OWNERS_CAP; idx++) {
        state->owner_bytes[idx] = lens[idx];
        memcpy(state->owner_emails + (size_t)idx * CHAN_SETUP_EMAIL_MAX, tail.bytes + place, lens[idx]);
        place += lens[idx];
    }
}

void chan_setup_owners_on_owners_seeded(void *raw_state, const ev_head *head,
                                        const people_owners_seeded *event, ev_bytes tail) {
    chan_setup_state *state = raw_state;
    uint8_t lens[CHAN_SETUP_OWNERS_CAP];
    if (state == NULL || head == NULL || event == NULL) return;
    lens[0] = event->email_1_bytes;
    lens[1] = event->email_2_bytes;
    lens[2] = event->email_3_bytes;
    lens[3] = event->email_4_bytes;
    if (!chan_setup_owners_valid(event, lens, tail)) { chan_setup_bump_unapplied(state); return; }
    if (state->owners_held != 0u && ev_source_seq(head) < state->owners_seq) return;
    state->owners_held = 1u;
    state->owners_seq = ev_source_seq(head);
    chan_setup_replace_owners(state, lens, event->count, tail);
}

static bool chan_setup_audit_valid(const channels_setup_audited *event) {
    if (event->action > CALL_TOOL_MAX || event->caller > CALL_CALLER_LOGGED) return false;
    if (event->setting_kind > CHANNELS_SETUP_SETTING_MAX) return false;
    if (event->outcome < CHANNELS_SETUP_OUTCOME_ALLOWED || event->outcome > CHANNELS_SETUP_OUTCOME_INVALID) {
        return false;
    }
    return event->reason <= CHANNELS_SETUP_REASON_MAX && chan_setup_all_zero(event->reserved, sizeof event->reserved);
}

void chan_setup_owners_on_audited(void *raw_state, const ev_head *head, const channels_setup_audited *event) {
    chan_setup_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!chan_setup_audit_valid(event)) { chan_setup_bump_unapplied(state); return; }
    slot = state->audit_head % CHAN_SETUP_AUDIT_CAP;
    state->audits[slot] = *event;
    state->audit_head = (slot + 1u) % CHAN_SETUP_AUDIT_CAP;
    if (state->audit_count < CHAN_SETUP_AUDIT_CAP) state->audit_count += 1u;
    if (state->audit_total < UINT32_MAX) state->audit_total += 1u;
}

static unsigned char chan_setup_lower_byte(const char *text, size_t pos) {
    unsigned char byte = 0u;
    memcpy(&byte, text + pos, 1u);
    if (byte >= 'A' && byte <= 'Z') {
        uint32_t lowered = (uint32_t)byte + 32u;
        memcpy(&byte, &lowered, 1u);
    }
    return byte;
}

static bool chan_setup_same_email(const char *left, uint32_t left_len, const char *right, uint32_t right_len) {
    if (left_len != right_len || left_len < CHAN_SETUP_OWNER_EMAIL_MIN || left_len > CHAN_SETUP_EMAIL_MAX) {
        return false;
    }
    for (size_t pos = 0u; pos < left_len; pos++) {
        if (chan_setup_lower_byte(left, pos) != chan_setup_lower_byte(right, pos)) return false;
    }
    return true;
}

static bool chan_setup_matches_seeded(const chan_setup_state *state, const chan_setup_person *person) {
    for (uint32_t idx = 0u; idx < state->owner_count && idx < CHAN_SETUP_OWNERS_CAP; idx++) {
        const char *owner = state->owner_emails + (size_t)idx * CHAN_SETUP_EMAIL_MAX;
        if (chan_setup_same_email(owner, state->owner_bytes[idx], person->email, person->email_bytes)) return true;
    }
    return false;
}

bool chan_setup_is_owner(const chan_setup_state *state, const call_ticket *ticket) {
    const chan_setup_person *person;
    if (state == NULL || ticket == NULL || ticket->caller != CALL_CALLER_PERSON) return false;
    if (ticket->person == 0u || ticket->person > CHAN_SETUP_PEOPLE_CAP) return false;
    person = &state->people[ticket->person - 1u];
    return person->number == ticket->person && person->active == 1u && chan_setup_matches_seeded(state, person);
}

static bool chan_setup_fold_seeded(chan_setup_state *state, const ev_head *head, const unsigned char *bytes) {
    people_owners_seeded item;
    uint32_t fixed = 0u;
    ev_bytes tail;
    if (head->kind != POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED || head->len < sizeof item) return false;
    (void)chan_setup_narrow_u32(sizeof item, &fixed);
    tail = (ev_bytes){.bytes = bytes + fixed, .len = head->len - fixed};
    memcpy(&item, bytes, sizeof item);
    chan_setup_owners_on_owners_seeded(state, head, &item, tail);
    return true;
}

static bool chan_setup_fold_tailed(chan_setup_state *state, const ev_head *head, const unsigned char *bytes) {
    uint32_t fixed = 0u;
    if (head->kind == POSTING_FOREIGN_PEOPLE_ADDED && head->len >= sizeof(people_added)) {
        people_added item;
        (void)chan_setup_narrow_u32(sizeof item, &fixed);
        memcpy(&item, bytes, sizeof item);
        chan_setup_owners_on_added(state, head, &item, (ev_bytes){bytes + fixed, head->len - fixed, 0u});
        return true;
    }
    if (head->kind == POSTING_FOREIGN_PEOPLE_EMAIL_SET && head->len >= sizeof(people_email_set)) {
        people_email_set item;
        (void)chan_setup_narrow_u32(sizeof item, &fixed);
        memcpy(&item, bytes, sizeof item);
        chan_setup_owners_on_email_set(state, head, &item, (ev_bytes){bytes + fixed, head->len - fixed, 0u});
        return true;
    }
    return chan_setup_fold_seeded(state, head, bytes);
}

bool chan_setup_fold(chan_setup_state *state, const ev_head *head, const void *payload) {
    if (state == NULL || head == NULL || (head->len > 0u && payload == NULL)) return false;
    if (chan_setup_fold_tailed(state, head, payload)) return true;
    if (head->kind == POSTING_FOREIGN_PEOPLE_REMOVED && head->len == sizeof(people_removed)) {
        people_removed item;
        memcpy(&item, payload, sizeof item);
        chan_setup_owners_on_removed(state, head, &item);
        return true;
    }
    if (head->kind == CHANNELS_SETUP_AUDITED && head->len == sizeof(channels_setup_audited)) {
        channels_setup_audited item;
        memcpy(&item, payload, sizeof item);
        chan_setup_owners_on_audited(state, head, &item);
        return true;
    }
    chan_setup_bump_unapplied(state);
    return false;
}

uint32_t chan_setup_audit_total(const chan_setup_state *state) {
    return state == NULL ? 0u : state->audit_total;
}

const channels_setup_audited *chan_setup_audit_last(const chan_setup_state *state) {
    uint32_t slot;
    if (state == NULL || state->audit_count == 0u) return NULL;
    slot = (state->audit_head + CHAN_SETUP_AUDIT_CAP - 1u) % CHAN_SETUP_AUDIT_CAP;
    return &state->audits[slot];
}

uint32_t chan_setup_owner_count(const chan_setup_state *state) {
    if (state == NULL) return 0u;
    return state->owner_count <= CHAN_SETUP_OWNERS_CAP ? state->owner_count : CHAN_SETUP_OWNERS_CAP;
}

uint32_t chan_setup_unapplied_count(const chan_setup_state *state) {
    return state == NULL ? 0u : state->unapplied;
}
