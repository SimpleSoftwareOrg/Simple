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
};

static const ev_fold knowhow_keep_text_folds[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .fold = knowhow_keep_text_thunk_article_set},
};

static const ev_selector knowhow_keep_selectors[] = {
    {.name = "knowhow.book", .offset = offsetof(knowhow_keep_state, book), .bytes = sizeof(knowhow_book),
     .folds = knowhow_keep_book_folds, .fold_count = sizeof knowhow_keep_book_folds / sizeof knowhow_keep_book_folds[0]},
    {.name = "knowhow.text", .offset = offsetof(knowhow_keep_state, text), .bytes = sizeof(knowhow_text),
     .folds = knowhow_keep_text_folds, .fold_count = sizeof knowhow_keep_text_folds / sizeof knowhow_keep_text_folds[0]},
};

const ev_module knowhow_keep_module = {
    .name = "knowhow.keep",
    .selectors = knowhow_keep_selectors,
    .selector_count = sizeof knowhow_keep_selectors / sizeof knowhow_keep_selectors[0],
    .state_bytes = sizeof(knowhow_keep_state),
};
