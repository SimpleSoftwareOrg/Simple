#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/shared/house_roles/house_roles.h"

static const house_roles_person *person_of(const house_roles_book *book, uint32_t person) {
    if (book == NULL || person == 0u || person > HOUSE_ROLES_PEOPLE) return NULL;
    if (book->people[person - 1u].number != person) return NULL;
    return &book->people[person - 1u];
}

static unsigned char ascii_lower(const char *text, size_t place) {
    unsigned char byte;
    memcpy(&byte, text + place, 1);
    if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
    return byte;
}

static bool same_email(const char *left, uint32_t left_bytes, const char *right, uint32_t right_bytes) {
    if (left_bytes != right_bytes || left_bytes < HOUSE_ROLES_OWNER_EMAIL_MIN || left_bytes > HOUSE_ROLES_TEXT) return false;
    for (size_t place = 0; place < left_bytes; place++) {
        if (ascii_lower(left, place) != ascii_lower(right, place)) return false;
    }
    return true;
}

static bool is_owner(const house_roles_book *book, const house_roles_person *person) {
    for (uint32_t index = 0; index < book->owner_count && index < HOUSE_ROLES_OWNERS; index++) {
        if (same_email(book->owners[index], book->owner_bytes[index], person->email, person->email_bytes)) return true;
    }
    return false;
}

house_caller house_roles_caller(const house_roles_book *book, const call_ticket *ticket) {
    house_caller caller = {.role = HOUSE_ROLE_NONE};
    const house_roles_person *person = NULL;
    if (ticket == NULL) return caller;
    caller.person = ticket->person;
    caller.caller_class = ticket->caller;
    person = person_of(book, ticket->person);
    if (person == NULL || person->active != 1u) return caller;
    caller.active = true;
    caller.role = is_owner(book, person) ? HOUSE_ROLE_OWNER : HOUSE_ROLE_STAFF;
    return caller;
}

core_str_t house_roles_name(const house_roles_book *book, uint32_t person) {
    const house_roles_person *record = person_of(book, person);
    if (record == NULL || record->name_bytes > HOUSE_ROLES_TEXT) return (core_str_t){NULL, 0};
    return (core_str_t){record->name, record->name_bytes};
}

bool house_roles_active(const house_roles_book *book, uint32_t person) {
    const house_roles_person *record = person_of(book, person);
    return record != NULL && record->active == 1u;
}
