#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_media/src/cases_media_glue.h"

static void cases_media_book_thunk_media_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_media_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_media_book_on_media_set(state, head, &event, tail);
}

static void cases_media_book_thunk_erased(void *state, const ev_head *head, const unsigned char *payload) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_media_book_on_erased(state, head, &event, tail);
}

static void cases_media_book_thunk_media_removed(void *state, const ev_head *head, const unsigned char *payload) {
    cases_media_removed event;
    memcpy(&event, payload, sizeof event);
    cases_media_book_on_media_removed(state, head, &event);
}

static void cases_media_desk_thunk_article_upload(void *state, const ev_head *head, const unsigned char *payload) {
    cases_article_upload event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_article_upload(state, head, &event);
}

static void cases_media_desk_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_started(state, head, &event);
}

static void cases_media_desk_thunk_upload_opened(void *state, const ev_head *head, const unsigned char *payload) {
    cases_upload_opened event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_upload_opened(state, head, &event);
}

static void cases_media_desk_thunk_media_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_media_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_media_desk_on_media_set(state, head, &event, tail);
}

static void cases_media_desk_thunk_media_seen(void *state, const ev_head *head, const unsigned char *payload) {
    cases_media_seen event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_media_seen(state, head, &event);
}

static void cases_media_desk_thunk_upload_sent(void *state, const ev_head *head, const unsigned char *payload) {
    upload_sent event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_upload_sent(state, head, &event);
}

static void cases_media_desk_thunk_upload_revoked(void *state, const ev_head *head, const unsigned char *payload) {
    upload_revoked event;
    memcpy(&event, payload, sizeof event);
    cases_media_desk_on_upload_revoked(state, head, &event);
}

static const ev_fold cases_media_book_folds[] = {
    {.kind = CASES_MEDIA_SET, .least = sizeof(cases_media_set), .entry = &cases_media_set_entry,
     .fold = cases_media_book_thunk_media_set},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .fold = cases_media_book_thunk_erased},
    {.kind = CASES_MEDIA_REMOVED, .least = sizeof(cases_media_removed), .entry = &cases_media_removed_entry,
     .fold = cases_media_book_thunk_media_removed},
};

static const ev_fold cases_media_desk_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = cases_media_desk_thunk_started},
    {.kind = CASES_UPLOAD_OPENED, .least = sizeof(cases_upload_opened), .entry = &cases_upload_opened_entry,
     .fold = cases_media_desk_thunk_upload_opened},
    {.kind = CASES_MEDIA_SET, .least = sizeof(cases_media_set), .entry = &cases_media_set_entry,
     .fold = cases_media_desk_thunk_media_set},
    {.kind = CASES_MEDIA_SEEN, .least = sizeof(cases_media_seen), .entry = &cases_media_seen_entry,
     .fold = cases_media_desk_thunk_media_seen},
    {.kind = CASES_UPLOAD_SENT, .least = sizeof(upload_sent), .entry = &upload_sent_entry, .fold = cases_media_desk_thunk_upload_sent},
    {.kind = CASES_UPLOAD_REVOKED, .least = sizeof(upload_revoked), .entry = &upload_revoked_entry,
     .fold = cases_media_desk_thunk_upload_revoked},
    {.kind = CASES_ARTICLE_UPLOAD, .least = sizeof(cases_article_upload), .entry = &cases_article_upload_entry,
     .fold = cases_media_desk_thunk_article_upload},
};

static const ev_selector cases_media_selectors[] = {
    {.name = "cases.media", .offset = offsetof(cases_media_state, book), .bytes = sizeof(cases_media_book),
     .folds = cases_media_book_folds, .fold_count = sizeof cases_media_book_folds / sizeof cases_media_book_folds[0]},
    {.name = "cases.desk", .offset = offsetof(cases_media_state, desk), .bytes = sizeof(cases_media_desk),
     .folds = cases_media_desk_folds, .fold_count = sizeof cases_media_desk_folds / sizeof cases_media_desk_folds[0]},
};

const ev_module cases_media_module = {
    .name = "cases.media",
    .selectors = cases_media_selectors,
    .selector_count = sizeof cases_media_selectors / sizeof cases_media_selectors[0],
    .state_bytes = sizeof(cases_media_state),
};
