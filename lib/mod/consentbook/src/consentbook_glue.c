#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/consentbook/src/consentbook_glue.h"

static void consentbook_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    consentbook_on_started(view, head, &event, out);
}

static void consentbook_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    consentbook_wanted event;
    memcpy(&event, payload, sizeof event);
    consentbook_on_wanted(view, head, &event, out);
}

static void consentbook_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    consentbook_answered event;
    memcpy(&event, payload, sizeof event);
    consentbook_book_on_answered(state, head, &event);
}

static void consentbook_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    consentbook_refused event;
    memcpy(&event, payload, sizeof event);
    consentbook_book_on_refused(state, head, &event);
}

static void consentbook_book_thunk_switched(void *state, const ev_head *head, const unsigned char *payload) {
    consentbook_switched event;
    memcpy(&event, payload, sizeof event);
    consentbook_book_on_switched(state, head, &event);
}

static void consentbook_book_thunk_forgotten(void *state, const ev_head *head, const unsigned char *payload) {
    consentbook_forgotten event;
    memcpy(&event, payload, sizeof event);
    consentbook_book_on_forgotten(state, head, &event);
}

static const ev_entry *const consentbook_slots[] = {&consentbook_wanted_entry, &consentbook_answered_entry, &consentbook_refused_entry,
                                                    &consentbook_switched_entry, &consentbook_forgotten_entry};

static const ev_emit consentbook_started_emits[] = {
    {.kind = CONSENTBOOK_SLOT_SWITCHED, .most = CONSENTBOOK_CLASSES, .entry = &consentbook_switched_entry}};

static const ev_emit consentbook_wanted_emits[] = {
    {.kind = CONSENTBOOK_SLOT_ANSWERED, .most = 1, .entry = &consentbook_answered_entry},
    {.kind = CONSENTBOOK_SLOT_REFUSED, .most = 1, .entry = &consentbook_refused_entry}};

static const ev_handler consentbook_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = consentbook_thunk_started,
     .emits = consentbook_started_emits, .emit_count = sizeof consentbook_started_emits / sizeof consentbook_started_emits[0]},
    {.kind = CONSENTBOOK_SLOT_WANTED, .least = sizeof(consentbook_wanted), .entry = &consentbook_wanted_entry,
     .handle = consentbook_thunk_wanted, .emits = consentbook_wanted_emits,
     .emit_count = sizeof consentbook_wanted_emits / sizeof consentbook_wanted_emits[0]},
};

static const ev_fold consentbook_book_folds[] = {
    {.kind = CONSENTBOOK_SLOT_ANSWERED, .least = sizeof(consentbook_answered), .entry = &consentbook_answered_entry,
     .fold = consentbook_book_thunk_answered},
    {.kind = CONSENTBOOK_SLOT_REFUSED, .least = sizeof(consentbook_refused), .entry = &consentbook_refused_entry,
     .fold = consentbook_book_thunk_refused},
    {.kind = CONSENTBOOK_SLOT_SWITCHED, .least = sizeof(consentbook_switched), .entry = &consentbook_switched_entry,
     .fold = consentbook_book_thunk_switched},
    {.kind = CONSENTBOOK_SLOT_FORGOTTEN, .least = sizeof(consentbook_forgotten), .entry = &consentbook_forgotten_entry,
     .fold = consentbook_book_thunk_forgotten},
};

static const ev_selector consentbook_selectors[] = {
    {.name = "consentbook.book", .offset = offsetof(consentbook_state, book), .bytes = sizeof(consentbook_book),
     .folds = consentbook_book_folds,
     .fold_count = sizeof consentbook_book_folds / sizeof consentbook_book_folds[0]},
};

static const ev_read consentbook_reads[] = {
    {.selector = "consentbook.settings", .bytes = sizeof(consentbook_settings)},
    {.selector = "consentbook.book", .bytes = sizeof(consentbook_book)},
};

const ev_module consentbook_module = {
    .name = "consentbook.keep",
    .handlers = consentbook_handlers,
    .handler_count = sizeof consentbook_handlers / sizeof consentbook_handlers[0],
    .reads = consentbook_reads,
    .read_count = sizeof consentbook_reads / sizeof consentbook_reads[0],
    .selectors = consentbook_selectors,
    .selector_count = sizeof consentbook_selectors / sizeof consentbook_selectors[0],
    .slots = consentbook_slots,
    .slot_count = sizeof consentbook_slots / sizeof consentbook_slots[0],
    .state_bytes = sizeof(consentbook_state),
};

const consentbook_settings *consentbook_read_settings(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(consentbook_settings));
}

const consentbook_book *consentbook_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(consentbook_book));
}

bool consentbook_emit_answered(ev_out *out, const consentbook_answered *event) {
    unsigned char *payload = ev_reserve(out, CONSENTBOOK_SLOT_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool consentbook_emit_refused(ev_out *out, const consentbook_refused *event) {
    unsigned char *payload = ev_reserve(out, CONSENTBOOK_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool consentbook_emit_switched(ev_out *out, const consentbook_switched *event) {
    unsigned char *payload = ev_reserve(out, CONSENTBOOK_SLOT_SWITCHED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
