#include <stddef.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"

static void knowhow_keep_book_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_article_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    knowhow_keep_book_on_article_set(state, head, &event, tail);
}

static void knowhow_keep_book_thunk_body_stored(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_body_stored event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_body_stored(state, head, &event);
}

static void knowhow_keep_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_started(state, head, &event);
}

static void knowhow_keep_book_thunk_linked(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_linked event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_linked(state, head, &event);
}

static void knowhow_keep_book_thunk_checked(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_checked event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_checked(state, head, &event);
}

static void knowhow_keep_book_thunk_archived(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_archived event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_archived(state, head, &event);
}

static void knowhow_keep_book_thunk_required_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_required_set event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_required_set(state, head, &event);
}

static void knowhow_keep_book_thunk_readers_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_readers_set event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_book_on_readers_set(state, head, &event);
}

static void knowhow_keep_receipts_thunk_read(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_read event;
    memcpy(&event, payload, sizeof event);
    knowhow_keep_receipts_on_read(state, head, &event);
}

static void knowhow_keep_text_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_article_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    knowhow_keep_text_on_article_set(state, head, &event, tail);
}

static const ev_fold knowhow_keep_book_folds[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .fold = knowhow_keep_book_thunk_article_set},
    {.kind = KNOWHOW_BODY_STORED, .least = sizeof(knowhow_body_stored), .entry = &knowhow_body_stored_entry,
     .fold = knowhow_keep_book_thunk_body_stored},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = knowhow_keep_book_thunk_started},
    {.kind = KNOWHOW_LINKED, .least = sizeof(knowhow_linked), .entry = &knowhow_linked_entry, .fold = knowhow_keep_book_thunk_linked},
    {.kind = KNOWHOW_CHECKED, .least = sizeof(knowhow_checked), .entry = &knowhow_checked_entry, .fold = knowhow_keep_book_thunk_checked},
    {.kind = KNOWHOW_ARCHIVED, .least = sizeof(knowhow_archived), .entry = &knowhow_archived_entry,
     .fold = knowhow_keep_book_thunk_archived},
    {.kind = KNOWHOW_REQUIRED_SET, .least = sizeof(knowhow_required_set), .entry = &knowhow_required_set_entry,
     .fold = knowhow_keep_book_thunk_required_set},
    {.kind = KNOWHOW_READERS_SET, .least = sizeof(knowhow_readers_set), .entry = &knowhow_readers_set_entry,
     .fold = knowhow_keep_book_thunk_readers_set},
};

static const ev_fold knowhow_keep_text_folds[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .fold = knowhow_keep_text_thunk_article_set},
};

static const ev_fold knowhow_keep_receipts_folds[] = {
    {.kind = KNOWHOW_READ, .least = sizeof(knowhow_read), .entry = &knowhow_read_entry, .fold = knowhow_keep_receipts_thunk_read},
};

static const ev_selector knowhow_keep_selectors[] = {
    {.name = "knowhow.book", .offset = offsetof(knowhow_keep_state, book), .bytes = sizeof(knowhow_book),
     .folds = knowhow_keep_book_folds, .fold_count = sizeof knowhow_keep_book_folds / sizeof knowhow_keep_book_folds[0]},
    {.name = "knowhow.text", .offset = offsetof(knowhow_keep_state, text), .bytes = sizeof(knowhow_text),
     .folds = knowhow_keep_text_folds, .fold_count = sizeof knowhow_keep_text_folds / sizeof knowhow_keep_text_folds[0]},
    {.name = "knowhow.receipts", .offset = offsetof(knowhow_keep_state, receipts), .bytes = sizeof(knowhow_receipts),
     .folds = knowhow_keep_receipts_folds,
     .fold_count = sizeof knowhow_keep_receipts_folds / sizeof knowhow_keep_receipts_folds[0]},
};

const ev_module knowhow_keep_module = {
    .name = "knowhow.keep",
    .selectors = knowhow_keep_selectors,
    .selector_count = sizeof knowhow_keep_selectors / sizeof knowhow_keep_selectors[0],
    .state_bytes = sizeof(knowhow_keep_state),
};
