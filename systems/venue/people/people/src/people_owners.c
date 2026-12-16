#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

static void people_owner_lengths(const people_owners_seeded *event, uint8_t *lengths) {
    lengths[0] = event->email_1_bytes;
    lengths[1] = event->email_2_bytes;
    lengths[2] = event->email_3_bytes;
    lengths[3] = event->email_4_bytes;
}

static bool people_owner_length_ok(uint32_t length) {
    return length >= PEOPLE_OWNER_EMAIL_MIN && length <= PEOPLE_EMAIL_MAX;
}

static bool people_owners_fixed_holds(const people_owners_seeded *event, ev_bytes tail) {
    if (event->count > PEOPLE_OWNERS_MAX || (tail.bytes == NULL && tail.len != 0u)) return false;
    for (uint32_t index = 0; index < PEOPLE_OWNERS_SEEDED_RESERVED_BYTES; index++) {
        if (event->reserved[index] != 0u) return false;
    }
    return true;
}

static bool people_owners_hold(const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    if (!people_owners_fixed_holds(event, tail)) return false;
    for (uint32_t index = 0; index < PEOPLE_OWNERS_MAX; index++) {
        bool listed = index < event->count;
        if (listed && !people_owner_length_ok(lengths[index])) return false;
        if (!listed && lengths[index] != 0u) return false;
        sum += lengths[index];
    }
    return sum == tail.len;
}

void people_owners_on_owners_seeded(people_owners *state, const ev_head *head, const people_owners_seeded *event, ev_bytes tail) {
    uint8_t lengths[PEOPLE_OWNERS_MAX];
    uint32_t place = 0;
    (void)head;
    people_owner_lengths(event, lengths);
    if (!people_owners_hold(event, lengths, tail)) return;
    memset(state, 0, sizeof *state);
    state->count = event->count;
    for (uint32_t index = 0; index < state->count && index < PEOPLE_OWNERS_MAX; index++) {
        state->email_bytes[index] = lengths[index];
        memcpy(state->email[index], tail.bytes + place, lengths[index]);
        place += lengths[index];
    }
}

static unsigned char people_ascii_lower(core_str_t text, size_t place) {
    unsigned char byte;
    memcpy(&byte, text.ptr + place, 1);
    if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
    return byte;
}

static bool people_same_email(core_str_t left, core_str_t right) {
    if (left.len != right.len || left.len == 0u) return false;
    for (size_t place = 0; place < left.len; place++) {
        if (people_ascii_lower(left, place) != people_ascii_lower(right, place)) return false;
    }
    return true;
}

static core_str_t people_owner_email(const people_owners *owners, uint32_t index) {
    uint32_t length = owners->email_bytes[index];
    if (!people_owner_length_ok(length)) return (core_str_t){NULL, 0};
    return (core_str_t){owners->email[index], length};
}

bool people_owner_listed(const people_owners *owners, core_str_t email) {
    for (uint32_t index = 0; index < owners->count && index < PEOPLE_OWNERS_MAX; index++) {
        if (people_same_email(people_owner_email(owners, index), email)) return true;
    }
    return false;
}

bool people_owner_is(const people_owners *owners, const venue_people_people *people, const call_ticket *ticket) {
    if (ticket->caller != CALL_CALLER_PERSON || !venue_people_active(people, ticket->person)) return false;
    return people_owner_listed(owners, venue_people_email(people, ticket->person));
}

bool people_owner_allows(const people_owners *owners, const venue_people_people *people, const call_ticket *ticket) {
    return owners->count == 0u || people_owner_is(owners, people, ticket);
}

bool people_owner_refused(const ev_view *view, const people_request *request, ev_out *out) {
    const people_owners *owners = people_read_owners(view);
    const venue_people_people *people = people_read_people(view);
    people_problem problem = {.reason = PEOPLE_REJECT_NOT_OWNER};
    if (owners != NULL && people != NULL && people_owner_allows(owners, people, &request->call->ticket)) return false;
    (void)people_refuse(out, request, &problem);
    return true;
}
