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

static void publications_thunk_pub_due_checked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    editorial_pub_due_wanted event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_due_checked(view, head, &event, out);
}

static void publications_thunk_pub_flight_report(const ev_view *view, const ev_head *head,
                                                 const unsigned char *payload, ev_out *out) {
    editorial_pub_flight_report event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_flight_report(view, head, &event, out);
}

static void publications_thunk_pub_live_report(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    editorial_pub_live_report event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_live_report(view, head, &event, out);
}

static void publications_thunk_pub_failed_report(const ev_view *view, const ev_head *head,
                                                 const unsigned char *payload, ev_out *out) {
    editorial_pub_failed_report event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_failed_report(view, head, &event, out);
}

static void publications_thunk_pub_unknown_report(const ev_view *view, const ev_head *head,
                                                  const unsigned char *payload, ev_out *out) {
    editorial_pub_unknown_report event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_unknown_report(view, head, &event, out);
}

static void publications_thunk_pub_wait_report(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    editorial_pub_wait_report event;
    memcpy(&event, payload, sizeof event);
    publications_on_pub_wait_report(view, head, &event, out);
}

static const ev_emit publications_due_emits[] = {
    {.kind = EDITORIAL_PUB_DUE, .most = 1, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit publications_flight_emits[] = {
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .most = 1, .entry = &editorial_pub_in_flight_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit publications_live_emits[] = {
    {.kind = EDITORIAL_PUB_LIVE, .most = 1, .entry = &editorial_pub_live_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit publications_failed_emits[] = {
    {.kind = EDITORIAL_PUB_FAILED, .most = 1, .entry = &editorial_pub_failed_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit publications_unknown_emits[] = {
    {.kind = EDITORIAL_PUB_UNKNOWN, .most = 1, .entry = &editorial_pub_unknown_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit publications_wait_emits[] = {
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .most = 1, .entry = &editorial_pub_waits_person_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_handler publications_handlers[] = {
    {.kind = EDITORIAL_PUB_DUE_CHECKED, .least = sizeof(editorial_pub_due_wanted),
     .entry = &editorial_pub_due_checked_entry, .handle = publications_thunk_pub_due_checked,
     .emits = publications_due_emits, .emit_count = sizeof publications_due_emits / sizeof publications_due_emits[0]},
    {.kind = EDITORIAL_PUB_FLIGHT_REPORT, .least = sizeof(editorial_pub_flight_report),
     .entry = &editorial_pub_flight_report_entry, .handle = publications_thunk_pub_flight_report,
     .emits = publications_flight_emits,
     .emit_count = sizeof publications_flight_emits / sizeof publications_flight_emits[0]},
    {.kind = EDITORIAL_PUB_LIVE_REPORT, .least = sizeof(editorial_pub_live_report),
     .entry = &editorial_pub_live_report_entry, .handle = publications_thunk_pub_live_report,
     .emits = publications_live_emits,
     .emit_count = sizeof publications_live_emits / sizeof publications_live_emits[0]},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .least = sizeof(editorial_pub_failed_report),
     .entry = &editorial_pub_failed_report_entry, .handle = publications_thunk_pub_failed_report,
     .emits = publications_failed_emits,
     .emit_count = sizeof publications_failed_emits / sizeof publications_failed_emits[0]},
    {.kind = EDITORIAL_PUB_UNKNOWN_REPORT, .least = sizeof(editorial_pub_unknown_report),
     .entry = &editorial_pub_unknown_report_entry, .handle = publications_thunk_pub_unknown_report,
     .emits = publications_unknown_emits,
     .emit_count = sizeof publications_unknown_emits / sizeof publications_unknown_emits[0]},
    {.kind = EDITORIAL_PUB_WAIT_REPORT, .least = sizeof(editorial_pub_wait_report),
     .entry = &editorial_pub_wait_report_entry, .handle = publications_thunk_pub_wait_report,
     .emits = publications_wait_emits,
     .emit_count = sizeof publications_wait_emits / sizeof publications_wait_emits[0]},
};

static const ev_read publications_reads[] = {
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
};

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
    .handlers = publications_handlers,
    .handler_count = sizeof publications_handlers / sizeof publications_handlers[0],
    .reads = publications_reads,
    .read_count = sizeof publications_reads / sizeof publications_reads[0],
    .selectors = publications_selectors,
    .selector_count = sizeof publications_selectors / sizeof publications_selectors[0],
    .state_bytes = sizeof(publications_state),
    .scratch_bytes = sizeof(publications_emitted),
};

const publications_book *publications_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(publications_book));
}

bool publications_emit_pub_due(ev_out *out, const editorial_pub_due *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool publications_emit_pub_in_flight(ev_out *out, const editorial_pub_in_flight *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_IN_FLIGHT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *publications_emit_pub_live(ev_out *out, const editorial_pub_live *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_LIVE, EDITORIAL_PUB_LIVE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *publications_emit_pub_failed(ev_out *out, const editorial_pub_failed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FAILED, EDITORIAL_PUB_FAILED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool publications_emit_pub_unknown(ev_out *out, const editorial_pub_unknown *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_UNKNOWN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *publications_emit_pub_waits_person(ev_out *out, const editorial_pub_waits_person *event,
                                                  uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_WAITS_PERSON,
                                        EDITORIAL_PUB_WAITS_PERSON_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool publications_emit_rejected(ev_out *out, const editorial_rejected *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
