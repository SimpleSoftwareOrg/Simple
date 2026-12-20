#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static void publications_book_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_pub_due(state, head, &event);
}

static void publications_book_thunk_pub_in_flight(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_in_flight event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_pub_in_flight(state, head, &event);
}

static void publications_book_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    publications_book_on_pub_live(state, head, &event, tail);
}

static void publications_book_thunk_pub_failed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    publications_book_on_pub_failed(state, head, &event, tail);
}

static void publications_book_thunk_pub_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_unknown event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_pub_unknown(state, head, &event);
}

static void publications_book_thunk_pub_waits_person(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_waits_person event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    publications_book_on_pub_waits_person(state, head, &event, tail);
}

static void publications_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rejected event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_rejected(state, head, &event);
}

static void publications_book_thunk_channel_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_channel_set(state, head, &event);
}

static void publications_book_thunk_channel_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    publications_book_on_channel_desc(state, head, &event);
}

static const ev_fold publications_book_folds[] = {
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = publications_book_thunk_pub_due},
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .least = sizeof(editorial_pub_in_flight),
     .entry = &editorial_pub_in_flight_entry, .fold = publications_book_thunk_pub_in_flight},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = publications_book_thunk_pub_live},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .fold = publications_book_thunk_pub_failed},
    {.kind = EDITORIAL_PUB_UNKNOWN, .least = sizeof(editorial_pub_unknown),
     .entry = &editorial_pub_unknown_entry, .fold = publications_book_thunk_pub_unknown},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .least = sizeof(editorial_pub_waits_person),
     .entry = &editorial_pub_waits_person_entry, .fold = publications_book_thunk_pub_waits_person},
    {.kind = EDITORIAL_REJECTED, .least = sizeof(editorial_rejected),
     .entry = &editorial_rejected_entry, .fold = publications_book_thunk_rejected},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = publications_book_thunk_channel_set},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = publications_book_thunk_channel_desc},
};

static const ev_selector publications_selectors[] = {
    {.name = "editorial.publications", .offset = offsetof(publications_state, book), .bytes = sizeof(publications_book),
     .folds = publications_book_folds,
     .fold_count = sizeof publications_book_folds / sizeof publications_book_folds[0]},
};

const ev_module publications_module = {
    .name = "editorial.publications",
    .selectors = publications_selectors,
    .selector_count = sizeof publications_selectors / sizeof publications_selectors[0],
    .state_bytes = sizeof(publications_state),
};
