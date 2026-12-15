#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/src/club_venue_part.h"

static bool owners_next(core_str_t *rest, core_str_t *part) {
    core_str_t whole = *rest;
    if (rest->ptr == NULL) return false;
    if (!core_str_split_once(whole, (core_str_t){",", 1}, part, rest)) {
        *part = whole;
        *rest = (core_str_t){NULL, 0};
    }
    return true;
}

static unsigned char owners_lower(core_str_t text, size_t place) {
    unsigned char byte;
    memcpy(&byte, text.ptr + place, 1);
    if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
    return byte;
}

static bool owners_same(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t place = 0; place < left.len; place++) {
        if (owners_lower(left, place) != owners_lower(right, place)) return false;
    }
    return true;
}

static bool owners_held(const people_owners *owners, core_str_t email) {
    for (uint32_t index = 0; index < owners->count && index < PEOPLE_OWNERS_MAX; index++) {
        if (owners_same((core_str_t){owners->email[index], owners->email_bytes[index]}, email)) return true;
    }
    return false;
}

static club_venue_rule owners_rule(const people_owners *owners, core_str_t email) {
    if (owners->count >= PEOPLE_OWNERS_MAX) return VENUE_TOO_MANY_OWNERS;
    if (!people_email_ok(email)) return VENUE_NOT_EMAILS;
    return owners_held(owners, email) ? VENUE_REPEATED_EMAIL : VENUE_OK;
}

club_venue_refusal club_venue_owners(core_str_t value, people_owners *owners) {
    club_venue_refusal refusal = {VENUE_OK, VENUE_KEY_OWNERS};
    core_str_t rest = value;
    core_str_t email;
    memset(owners, 0, sizeof *owners);
    if (!club_venue_present(value)) return refusal;
    while (owners_next(&rest, &email)) {
        refusal.rule = owners_rule(owners, email);
        if (refusal.rule != VENUE_OK) break;
        owners->email_bytes[owners->count] = club_venue_length(email.len);
        memcpy(owners->email[owners->count], email.ptr, email.len);
        owners->count++;
    }
    if (refusal.rule != VENUE_OK) memset(owners, 0, sizeof *owners);
    return refusal;
}
