#include <stddef.h>
#include <string.h>

#include "systems/pictures/shared/picture_people/src/picture_people_internal.h"

static void picture_people_book_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    picture_people_book_on_added(state, head, &event, tail);
}

static void picture_people_book_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    picture_people_book_on_email_set(state, head, &event, tail);
}

static void picture_people_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    picture_people_book_on_removed(state, head, &event);
}

static void picture_people_book_thunk_approver(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_approver_set event;
    memcpy(&event, payload, sizeof event);
    picture_people_book_on_approver(state, head, &event);
}

static void picture_people_book_thunk_editor(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_editor_set event;
    memcpy(&event, payload, sizeof event);
    picture_people_book_on_editor(state, head, &event);
}

static const ev_fold picture_people_book_folds[] = {
    {.kind = PICTURES_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = picture_people_book_thunk_added},
    {.kind = PICTURES_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = picture_people_book_thunk_email_set},
    {.kind = PICTURES_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = picture_people_book_thunk_removed},
    {.kind = PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, .least = sizeof(editorial_posting_approver_set), .entry = &editorial_posting_approver_set_entry,
     .fold = picture_people_book_thunk_approver},
    {.kind = PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET, .least = sizeof(editorial_posting_editor_set), .entry = &editorial_posting_editor_set_entry,
     .fold = picture_people_book_thunk_editor},
};

static const ev_selector picture_people_selectors[] = {
    {.name = "pictures.people", .offset = offsetof(picture_people_state, book), .bytes = sizeof(picture_people_book),
     .folds = picture_people_book_folds, .fold_count = sizeof picture_people_book_folds / sizeof picture_people_book_folds[0]},
};

const ev_module picture_people_module = {
    .name = "pictures.people",
    .selectors = picture_people_selectors,
    .selector_count = sizeof picture_people_selectors / sizeof picture_people_selectors[0],
    .state_bytes = sizeof(picture_people_state),
};
