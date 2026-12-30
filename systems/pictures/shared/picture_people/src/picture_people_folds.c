#include <stdbool.h>
#include <string.h>

#include "lib/base/core/narrow.h"

#include "systems/pictures/shared/picture_people/src/picture_people_internal.h"

static void folds_refused(picture_people_book *book) {
    if (book->unapplied < UINT32_MAX) book->unapplied++;
}

static picture_people_person *folds_person(picture_people_book *book, uint32_t number) {
    if (number == 0 || number > PICTURE_PEOPLE_PEOPLE) {
        folds_refused(book);
        return NULL;
    }
    picture_people_person *person = &book->people[number - 1u];
    person->number = number;
    return person;
}

static void folds_email(picture_people_person *person, const uint8_t *bytes, uint32_t count) {
    memset(person->email, 0, sizeof person->email);
    if (count > 0) memcpy(person->email, bytes, count);
    person->email_bytes = core_at_most_u8(count, PICTURE_PEOPLE_EMAIL);
}

void picture_people_book_on_added(picture_people_book *book, const ev_head *head, const people_added *event, ev_bytes tail) {
    (void)head;
    if (event->email_bytes > PICTURE_PEOPLE_EMAIL || (uint32_t)event->name_bytes + event->email_bytes != tail.len) {
        folds_refused(book);
        return;
    }
    picture_people_person *person = folds_person(book, event->person);
    if (person == NULL) return;
    person->active = 1;
    folds_email(person, tail.bytes + event->name_bytes, event->email_bytes);
}

void picture_people_book_on_email_set(picture_people_book *book, const ev_head *head, const people_email_set *event, ev_bytes tail) {
    (void)head;
    if (event->email_bytes > PICTURE_PEOPLE_EMAIL || event->email_bytes != tail.len) {
        folds_refused(book);
        return;
    }
    picture_people_person *person = folds_person(book, event->person);
    if (person != NULL) folds_email(person, tail.bytes, event->email_bytes);
}

void picture_people_book_on_removed(picture_people_book *book, const ev_head *head, const people_removed *event) {
    (void)head;
    picture_people_person *person = folds_person(book, event->person);
    if (person != NULL) person->active = 0;
}

static uint32_t folds_approvers(const picture_people_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PICTURE_PEOPLE_PEOPLE; index++) count += book->people[index].approver == 1 ? 1u : 0u;
    return count;
}

static bool folds_reserved_clear(const uint8_t *reserved, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) {
        if (reserved[index] != 0) return false;
    }
    return true;
}

static bool folds_approver_fits(const picture_people_book *book, const picture_people_person *person, uint8_t enabled) {
    return enabled == 0 || person->approver == 1 || folds_approvers(book) < PICTURE_PEOPLE_APPROVERS;
}

void picture_people_book_on_approver(picture_people_book *book, const ev_head *head, const editorial_posting_approver_set *event) {
    (void)head;
    if (event->enabled > 1 || !folds_reserved_clear(event->reserved, sizeof event->reserved)) {
        folds_refused(book);
        return;
    }
    picture_people_person *person = folds_person(book, event->person);
    if (person == NULL) return;
    if (!folds_approver_fits(book, person, event->enabled)) {
        folds_refused(book);
        return;
    }
    person->approver = event->enabled;
}

void picture_people_book_on_editor(picture_people_book *book, const ev_head *head, const editorial_posting_editor_set *event) {
    (void)head;
    if (event->role > POSTING_ROLE_EDITOR || !folds_reserved_clear(event->reserved, sizeof event->reserved)) {
        folds_refused(book);
        return;
    }
    picture_people_person *person = folds_person(book, event->person);
    if (person == NULL) return;
    person->role = event->role;
}
