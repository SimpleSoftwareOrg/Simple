#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/screens/book/screens_people/screens_people.h"

static const screens_people_person *person_of(const screens_people_book *book, uint32_t person) {
    if (book == NULL || person == 0u || person > SCREENS_PEOPLE_PEOPLE) return NULL;
    if (book->people[person - 1u].number != person) return NULL;
    return &book->people[person - 1u];
}

static unsigned char ascii_lower(const char *text, size_t place) {
    unsigned char byte;
    memcpy(&byte, text + place, 1);
    if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
    return byte;
}

static bool same_email(core_str_t left, core_str_t right) {
    if (left.len != right.len || left.len < SCREENS_PEOPLE_OWNER_EMAIL_MIN || left.len > SCREENS_PEOPLE_TEXT) return false;
    for (size_t place = 0; place < left.len; place++) {
        if (ascii_lower(left.ptr, place) != ascii_lower(right.ptr, place)) return false;
    }
    return true;
}

bool screens_people_owns(const screens_people_book *book, uint32_t person) {
    const screens_people_person *record = person_of(book, person);
    if (record == NULL || record->active != 1u) return false;
    core_str_t email = {.ptr = record->email, .len = record->email_bytes};
    for (uint32_t index = 0; index < book->owner_count && index < SCREENS_PEOPLE_OWNERS; index++) {
        if (same_email(email, (core_str_t){.ptr = book->owners[index], .len = book->owner_bytes[index]})) return true;
    }
    return false;
}

core_str_t screens_people_name(const screens_people_book *book, uint32_t person) {
    const screens_people_person *record = person_of(book, person);
    if (record == NULL || record->name_bytes > SCREENS_PEOPLE_TEXT) return (core_str_t){NULL, 0};
    return (core_str_t){record->name, record->name_bytes};
}
