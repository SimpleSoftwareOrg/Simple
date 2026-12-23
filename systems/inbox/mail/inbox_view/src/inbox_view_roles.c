#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

static void inbox_view_roles_bump(inbox_view_roles_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1U;
}

static inbox_view_person *inbox_view_roles_slot(inbox_view_roles_book *state, uint32_t person) {
    if (person == 0U || person > INBOX_VIEW_PEOPLE_CAP) return NULL;
    state->people[person - 1U].number = person;
    return &state->people[person - 1U];
}

static bool inbox_view_roles_tail_ok(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > INBOX_VIEW_TEXT_MAX || second > INBOX_VIEW_TEXT_MAX) return false;
    if (tail.bytes == NULL && tail.len != 0U) return false;
    return tail.len == first + second;
}

static bool inbox_view_roles_newest(inbox_view_person *record, uint8_t part, uint64_t *kept_seq, uint64_t seq) {
    if ((record->held & part) != 0U && seq < *kept_seq) return false;
    record->held |= part;
    *kept_seq = seq;
    return true;
}

static void inbox_view_roles_store(char *field, uint8_t *length, const unsigned char *bytes, uint32_t count) {
    uint8_t count_u8 = 0;
    memset(field, 0, INBOX_VIEW_TEXT_MAX);
    if (count > 0U) memcpy(field, bytes, count);
    if (count <= UINT8_MAX) memcpy(&count_u8, &count, sizeof count_u8);
    *length = count_u8;
}

static void inbox_view_roles_set_name(inbox_view_person *record, uint64_t seq, ev_bytes slice) {
    if (inbox_view_roles_newest(record, INBOX_VIEW_HAS_NAME, &record->name_seq, seq)) {
        inbox_view_roles_store(record->name, &record->name_bytes, slice.bytes, slice.len);
    }
}

static void inbox_view_roles_set_email(inbox_view_person *record, uint64_t seq, ev_bytes slice) {
    if (inbox_view_roles_newest(record, INBOX_VIEW_HAS_EMAIL, &record->email_seq, seq)) {
        inbox_view_roles_store(record->email, &record->email_bytes, slice.bytes, slice.len);
    }
}

void inbox_view_roles_book_on_added(inbox_view_roles_book *state, const ev_head *head,
                                    const people_added *event, ev_bytes tail) {
    inbox_view_person *record;
    ev_bytes name_slice = {.bytes = tail.bytes, .len = event->name_bytes};
    ev_bytes email_slice = {.bytes = tail.bytes + event->name_bytes, .len = event->email_bytes};
    if (event->person == 0U || event->person > INBOX_VIEW_PEOPLE_CAP ||
        !inbox_view_roles_tail_ok(tail, event->name_bytes, event->email_bytes)) {
        inbox_view_roles_bump(state);
        return;
    }
    record = inbox_view_roles_slot(state, event->person);
    if (inbox_view_roles_newest(record, INBOX_VIEW_HAS_ACTIVE, &record->active_seq, ev_source_seq(head))) {
        record->active = 1U;
    }
    inbox_view_roles_set_name(record, ev_source_seq(head), name_slice);
    inbox_view_roles_set_email(record, ev_source_seq(head), email_slice);
}

void inbox_view_roles_book_on_named(inbox_view_roles_book *state, const ev_head *head,
                                    const people_named *event, ev_bytes tail) {
    if (event->person == 0U || event->person > INBOX_VIEW_PEOPLE_CAP) {
        inbox_view_roles_bump(state);
        return;
    }
    if (!inbox_view_roles_tail_ok(tail, event->name_bytes, 0U)) {
        inbox_view_roles_bump(state);
        return;
    }
    inbox_view_roles_set_name(inbox_view_roles_slot(state, event->person), ev_source_seq(head),
                              (ev_bytes){.bytes = tail.bytes, .len = event->name_bytes});
}

void inbox_view_roles_book_on_email_set(inbox_view_roles_book *state, const ev_head *head,
                                        const people_email_set *event, ev_bytes tail) {
    if (event->person == 0U || event->person > INBOX_VIEW_PEOPLE_CAP) {
        inbox_view_roles_bump(state);
        return;
    }
    if (!inbox_view_roles_tail_ok(tail, 0U, event->email_bytes)) {
        inbox_view_roles_bump(state);
        return;
    }
    inbox_view_roles_set_email(inbox_view_roles_slot(state, event->person), ev_source_seq(head),
                               (ev_bytes){.bytes = tail.bytes, .len = event->email_bytes});
}

void inbox_view_roles_book_on_removed(inbox_view_roles_book *state, const ev_head *head,
                                      const people_removed *event) {
    inbox_view_person *record = inbox_view_roles_slot(state, event->person);
    if (record == NULL) {
        inbox_view_roles_bump(state);
        return;
    }
    if (inbox_view_roles_newest(record, INBOX_VIEW_HAS_ACTIVE, &record->active_seq, ev_source_seq(head))) {
        record->active = 0U;
    }
}

static bool inbox_view_owner_len_ok(uint8_t len, bool listed) {
    if (!listed) return len == 0U;
    return len >= INBOX_VIEW_OWNER_EMAIL_MIN && len <= INBOX_VIEW_TEXT_MAX;
}

static bool inbox_view_owners_valid(const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    if (event->count > INBOX_VIEW_OWNERS_MAX || (tail.bytes == NULL && tail.len != 0U)) return false;
    if (!inbox_view_all_zero(event->reserved, sizeof event->reserved)) return false;
    for (uint32_t index = 0; index < INBOX_VIEW_OWNERS_MAX; index++) {
        if (!inbox_view_owner_len_ok(lengths[index], index < event->count)) return false;
        sum += lengths[index];
    }
    return sum == tail.len;
}

static void inbox_view_owners_replace(inbox_view_roles_book *state, const uint8_t *lengths,
                                      uint8_t count, ev_bytes tail) {
    uint32_t place = 0;
    for (uint32_t index = 0; index < INBOX_VIEW_OWNERS_MAX; index++) {
        memset(state->owners[index], 0, INBOX_VIEW_TEXT_MAX);
        state->owner_bytes[index] = 0U;
    }
    state->owner_count = count;
    for (uint32_t index = 0; index < count && index < INBOX_VIEW_OWNERS_MAX; index++) {
        state->owner_bytes[index] = lengths[index];
        memcpy(state->owners[index], tail.bytes + place, lengths[index]);
        place += lengths[index];
    }
}

void inbox_view_roles_book_on_owners_seeded(inbox_view_roles_book *state, const ev_head *head,
                                            const people_owners_seeded *event, ev_bytes tail) {
    uint8_t lengths[INBOX_VIEW_OWNERS_MAX] = {
        event->email_1_bytes, event->email_2_bytes, event->email_3_bytes, event->email_4_bytes};
    if (!inbox_view_owners_valid(event, lengths, tail)) {
        inbox_view_roles_bump(state);
        return;
    }
    if (state->owners_held != 0U && ev_source_seq(head) < state->owners_seq) return;
    state->owners_held = 1U;
    state->owners_seq = ev_source_seq(head);
    inbox_view_owners_replace(state, lengths, event->count, tail);
}

static uint8_t inbox_view_ascii_lower(const char *text, size_t place) {
    uint8_t byte = 0;
    memcpy(&byte, text + place, 1U);
    if (byte >= 'A' && byte <= 'Z') byte += 32U;
    return byte;
}

static bool inbox_view_same_email(const char *left, uint32_t left_bytes, const char *right, uint32_t right_bytes) {
    if (left_bytes != right_bytes) return false;
    if (left_bytes < INBOX_VIEW_OWNER_EMAIL_MIN || left_bytes > INBOX_VIEW_TEXT_MAX) return false;
    for (size_t place = 0; place < left_bytes; place++) {
        if (inbox_view_ascii_lower(left, place) != inbox_view_ascii_lower(right, place)) return false;
    }
    return true;
}

static bool inbox_view_is_owner(const inbox_view_roles_book *roles, const inbox_view_person *person) {
    uint32_t count = roles->owner_count <= INBOX_VIEW_OWNERS_MAX ? roles->owner_count : INBOX_VIEW_OWNERS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        if (inbox_view_same_email(roles->owners[index], roles->owner_bytes[index],
                                  person->email, person->email_bytes)) {
            return true;
        }
    }
    return false;
}

inbox_view_caller inbox_view_caller_of(const inbox_view_roles_book *roles, const call_ticket *ticket) {
    inbox_view_caller caller = {.role = INBOX_VIEW_ROLE_NONE};
    const inbox_view_person *record;
    if (roles == NULL || ticket == NULL) return caller;
    caller.person = ticket->person;
    caller.caller_class = ticket->caller;
    if (ticket->person == 0U || ticket->person > INBOX_VIEW_PEOPLE_CAP) return caller;
    record = &roles->people[ticket->person - 1U];
    if (record->number != ticket->person || record->active != 1U) return caller;
    caller.active = true;
    caller.role = inbox_view_is_owner(roles, record) ? INBOX_VIEW_ROLE_OWNER : INBOX_VIEW_ROLE_STAFF;
    return caller;
}
