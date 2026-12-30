#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/advicebook/src/advicebook_glue.h"

static void advicebook_thunk_found(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    advicebook_found event;
    memcpy(&event, payload, sizeof event);
    advicebook_on_found(view, head, &event, out);
}

static void advicebook_book_thunk_found(void *state, const ev_head *head, const unsigned char *payload) {
    advicebook_found event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    advicebook_book_on_found(state, head, &event, tail);
}

static void advicebook_book_thunk_made(void *state, const ev_head *head, const unsigned char *payload) {
    advicebook_made event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    advicebook_book_on_made(state, head, &event, tail);
}

static void advicebook_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    advicebook_answered event;
    memcpy(&event, payload, sizeof event);
    advicebook_book_on_answered(state, head, &event);
}

static void advicebook_book_thunk_gone(void *state, const ev_head *head, const unsigned char *payload) {
    advicebook_gone event;
    memcpy(&event, payload, sizeof event);
    advicebook_book_on_gone(state, head, &event);
}

static const ev_entry *const advicebook_slots[] = {&advicebook_found_entry, &advicebook_made_entry, &advicebook_answered_entry,
                                                   &advicebook_gone_entry};

static const ev_emit advicebook_found_emits[] = {{.kind = ADVICEBOOK_SLOT_MADE, .most = 1, .entry = &advicebook_made_entry}};

static const ev_handler advicebook_handlers[] = {
    {.kind = ADVICEBOOK_SLOT_FOUND, .least = sizeof(advicebook_found), .entry = &advicebook_found_entry, .handle = advicebook_thunk_found,
     .emits = advicebook_found_emits, .emit_count = sizeof advicebook_found_emits / sizeof advicebook_found_emits[0]},
};

static const ev_fold advicebook_book_folds[] = {
    {.kind = ADVICEBOOK_SLOT_FOUND, .least = sizeof(advicebook_found), .entry = &advicebook_found_entry, .fold = advicebook_book_thunk_found},
    {.kind = ADVICEBOOK_SLOT_MADE, .least = sizeof(advicebook_made), .entry = &advicebook_made_entry, .fold = advicebook_book_thunk_made},
    {.kind = ADVICEBOOK_SLOT_ANSWERED, .least = sizeof(advicebook_answered), .entry = &advicebook_answered_entry,
     .fold = advicebook_book_thunk_answered},
    {.kind = ADVICEBOOK_SLOT_GONE, .least = sizeof(advicebook_gone), .entry = &advicebook_gone_entry, .fold = advicebook_book_thunk_gone},
};

static const ev_selector advicebook_selectors[] = {
    {.name = "advicebook.book", .offset = offsetof(advicebook_state, book), .bytes = sizeof(advicebook_book),
     .folds = advicebook_book_folds,
     .fold_count = sizeof advicebook_book_folds / sizeof advicebook_book_folds[0]},
};

static const ev_read advicebook_reads[] = {{.selector = "advicebook.book", .bytes = sizeof(advicebook_book)}};

const ev_module advicebook_module = {
    .name = "advicebook.keep",
    .handlers = advicebook_handlers,
    .handler_count = sizeof advicebook_handlers / sizeof advicebook_handlers[0],
    .reads = advicebook_reads,
    .read_count = sizeof advicebook_reads / sizeof advicebook_reads[0],
    .selectors = advicebook_selectors,
    .selector_count = sizeof advicebook_selectors / sizeof advicebook_selectors[0],
    .slots = advicebook_slots,
    .slot_count = sizeof advicebook_slots / sizeof advicebook_slots[0],
    .state_bytes = sizeof(advicebook_state),
};

const advicebook_book *advicebook_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(advicebook_book));
}

unsigned char *advicebook_emit_made(ev_out *out, const advicebook_made *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ADVICEBOOK_SLOT_MADE, ADVICEBOOK_MADE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
