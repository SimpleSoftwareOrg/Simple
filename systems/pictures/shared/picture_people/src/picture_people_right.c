#include <stdbool.h>
#include <string.h>

#include "systems/pictures/shared/picture_people/src/picture_people_internal.h"

static unsigned char right_lower(const char *text, size_t place) {
    unsigned char byte;
    memcpy(&byte, text + place, 1);
    if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
    return byte;
}

static bool right_same_email(const picture_people_person *person, core_str_t email) {
    if (person->email_bytes != email.len) return false;
    for (size_t place = 0; place < email.len; place++) {
        if (right_lower(person->email, place) != right_lower(email.ptr, place)) return false;
    }
    return true;
}

static const picture_people_person *right_only(const picture_people_book *book, core_str_t email) {
    const picture_people_person *found = NULL;
    for (uint32_t index = 0; index < PICTURE_PEOPLE_PEOPLE; index++) {
        const picture_people_person *person = &book->people[index];
        if (person->active != 1 || !right_same_email(person, email)) continue;
        if (found != NULL) return NULL;
        found = person;
    }
    return found;
}

static uint32_t right_of(const picture_people_person *person) {
    uint32_t right = person->role == POSTING_ROLE_EDITOR ? PICTURE_PEOPLE_BRINGS : PICTURE_PEOPLE_NONE;
    return person->approver == 1 ? right | PICTURE_PEOPLE_APPROVES : right;
}

uint32_t picture_people_right(const picture_people_book *book, core_str_t email, uint32_t *person) {
    *person = 0;
    if (book == NULL || email.ptr == NULL || email.len == 0 || email.len > PICTURE_PEOPLE_EMAIL) return PICTURE_PEOPLE_NONE;
    const picture_people_person *found = right_only(book, email);
    if (found == NULL) return PICTURE_PEOPLE_NONE;
    uint32_t right = right_of(found);
    if (right != PICTURE_PEOPLE_NONE) *person = found->number;
    return right;
}
