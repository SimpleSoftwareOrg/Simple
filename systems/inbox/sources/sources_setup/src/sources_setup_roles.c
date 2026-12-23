#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

static void sources_setup_roles_bump(sources_setup_roles_book *roles) {
    if (roles->unapplied < UINT32_MAX) roles->unapplied += 1U;
}

static sources_setup_person *sources_setup_roles_slot(sources_setup_roles_book *roles, uint32_t person) {
    if (person == 0U || person > SOURCES_SETUP_PEOPLE_CAP) return NULL;
    roles->people[person - 1U].number = person;
    return &roles->people[person - 1U];
}

static bool sources_setup_tail_ok(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > SOURCES_SETUP_TEXT_MAX || second > SOURCES_SETUP_TEXT_MAX) return false;
    if (tail.bytes == NULL && tail.len != 0U) return false;
    return tail.len == first + second;
}

static bool sources_setup_newest(sources_setup_person *record, uint8_t part, uint64_t *kept_seq, uint64_t seq) {
    if ((record->held & part) != 0U && seq < *kept_seq) return false;
    record->held |= part;
    *kept_seq = seq;
    return true;
}

static void sources_setup_store_text(char *field, uint8_t *length, const unsigned char *bytes, uint32_t count) {
    uint8_t count_u8 = 0;
    memset(field, 0, SOURCES_SETUP_TEXT_MAX);
    if (count > 0U) memcpy(field, bytes, count);
    if (count <= UINT8_MAX) memcpy(&count_u8, &count, sizeof count_u8);
    *length = count_u8;
}

static void sources_setup_set_name(sources_setup_person *record, uint64_t seq, ev_bytes slice) {
    if (sources_setup_newest(record, SOURCES_SETUP_HAS_NAME, &record->name_seq, seq)) {
        sources_setup_store_text(record->name, &record->name_bytes, slice.bytes, slice.len);
    }
}

static void sources_setup_set_email(sources_setup_person *record, uint64_t seq, ev_bytes slice) {
    if (sources_setup_newest(record, SOURCES_SETUP_HAS_EMAIL, &record->email_seq, seq)) {
        sources_setup_store_text(record->email, &record->email_bytes, slice.bytes, slice.len);
    }
}

void sources_setup_roles_on_added(void *state, const ev_head *head, const people_added *event, ev_bytes tail) {
    sources_setup_roles_book *roles = state;
    sources_setup_person *record;
    ev_bytes name_slice = {.bytes = tail.bytes, .len = event->name_bytes};
    ev_bytes email_slice = {.bytes = tail.bytes + event->name_bytes, .len = event->email_bytes};
    if (event->person == 0U || event->person > SOURCES_SETUP_PEOPLE_CAP ||
        !sources_setup_tail_ok(tail, event->name_bytes, event->email_bytes)) {
        sources_setup_roles_bump(roles);
        return;
    }
    record = sources_setup_roles_slot(roles, event->person);
    if (sources_setup_newest(record, SOURCES_SETUP_HAS_ACTIVE, &record->active_seq, ev_source_seq(head))) {
        record->active = 1U;
    }
    sources_setup_set_name(record, ev_source_seq(head), name_slice);
    sources_setup_set_email(record, ev_source_seq(head), email_slice);
}

void sources_setup_roles_on_named(void *state, const ev_head *head, const people_named *event, ev_bytes tail) {
    sources_setup_roles_book *roles = state;
    if (event->person == 0U || event->person > SOURCES_SETUP_PEOPLE_CAP ||
        !sources_setup_tail_ok(tail, event->name_bytes, 0U)) {
        sources_setup_roles_bump(roles);
        return;
    }
    sources_setup_set_name(sources_setup_roles_slot(roles, event->person), ev_source_seq(head),
                           (ev_bytes){.bytes = tail.bytes, .len = event->name_bytes});
}

void sources_setup_roles_on_email_set(void *state, const ev_head *head, const people_email_set *event, ev_bytes tail) {
    sources_setup_roles_book *roles = state;
    if (event->person == 0U || event->person > SOURCES_SETUP_PEOPLE_CAP ||
        !sources_setup_tail_ok(tail, 0U, event->email_bytes)) {
        sources_setup_roles_bump(roles);
        return;
    }
    sources_setup_set_email(sources_setup_roles_slot(roles, event->person), ev_source_seq(head),
                            (ev_bytes){.bytes = tail.bytes, .len = event->email_bytes});
}

void sources_setup_roles_on_removed(void *state, const ev_head *head, const people_removed *event) {
    sources_setup_roles_book *roles = state;
    sources_setup_person *record = sources_setup_roles_slot(roles, event->person);
    if (record == NULL) {
        sources_setup_roles_bump(roles);
        return;
    }
    if (sources_setup_newest(record, SOURCES_SETUP_HAS_ACTIVE, &record->active_seq, ev_source_seq(head))) {
        record->active = 0U;
    }
}

static bool sources_setup_owner_len_ok(uint8_t len, bool listed) {
    if (!listed) return len == 0U;
    return len >= SOURCES_SETUP_OWNER_EMAIL_MIN && len <= SOURCES_SETUP_TEXT_MAX;
}

static bool sources_setup_owners_ok(const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t total = 0;
    if (event->count > SOURCES_SETUP_OWNERS_MAX) return false;
    if (!sources_setup_all_zero(event->reserved, sizeof event->reserved)) return false;
    for (uint32_t index = 0; index < SOURCES_SETUP_OWNERS_MAX; index++) {
        if (!sources_setup_owner_len_ok(lengths[index], index < event->count)) return false;
        total += lengths[index];
    }
    return total == tail.len && (tail.len == 0U || tail.bytes != NULL);
}

void sources_setup_roles_on_owners(void *state, const ev_head *head, const people_owners_seeded *event,
                                   ev_bytes tail) {
    sources_setup_roles_book *roles = state;
    uint8_t lengths[SOURCES_SETUP_OWNERS_MAX] = {
        event->email_1_bytes, event->email_2_bytes, event->email_3_bytes, event->email_4_bytes};
    uint32_t offset = 0;
    if (!sources_setup_owners_ok(event, lengths, tail)) {
        sources_setup_roles_bump(roles);
        return;
    }
    if (roles->owners_held != 0U && ev_source_seq(head) < roles->owners_seq) return;
    roles->owners_held = 1U;
    roles->owners_seq = ev_source_seq(head);
    roles->owner_count = event->count;
    for (uint32_t index = 0; index < SOURCES_SETUP_OWNERS_MAX; index++) {
        sources_setup_store_text(roles->owners[index], &roles->owner_bytes[index],
                                 tail.bytes + offset, lengths[index]);
        offset += lengths[index];
    }
}

static uint8_t sources_setup_lower_byte(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') byte += 32U;
    return byte;
}

static bool sources_setup_email_eq(const char *left, uint8_t left_len, const char *right, uint8_t right_len) {
    if (left_len != right_len || left_len == 0U) return false;
    for (uint8_t index = 0; index < left_len; index++) {
        if (sources_setup_lower_byte((uint8_t)left[index]) != sources_setup_lower_byte((uint8_t)right[index])) {
            return false;
        }
    }
    return true;
}

static bool sources_setup_is_owner_email(const sources_setup_roles_book *roles, const char *email, uint8_t len) {
    for (uint32_t index = 0; index < roles->owner_count && index < SOURCES_SETUP_OWNERS_MAX; index++) {
        if (sources_setup_email_eq(roles->owners[index], roles->owner_bytes[index], email, len)) return true;
    }
    return false;
}

sources_setup_caller sources_setup_caller_of(const sources_setup_roles_book *roles, const call_ticket *ticket) {
    sources_setup_caller result = {.person = ticket->person, .caller_class = ticket->caller,
                                   .role = SOURCES_SETUP_ROLE_NONE, .active = false};
    const sources_setup_person *record;
    if (roles == NULL || ticket->person == 0U || ticket->person > SOURCES_SETUP_PEOPLE_CAP) return result;
    record = &roles->people[ticket->person - 1U];
    if ((record->held & SOURCES_SETUP_HAS_ACTIVE) == 0U || record->active == 0U) return result;
    result.active = true;
    result.role = sources_setup_is_owner_email(roles, record->email, record->email_bytes)
                      ? SOURCES_SETUP_ROLE_OWNER : SOURCES_SETUP_ROLE_STAFF;
    return result;
}
