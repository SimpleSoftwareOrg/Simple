#include <stddef.h>
#include <string.h>
#include "systems/posting/editorial/publications/src/publications_glue.h"

static void publications_book_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); publications_book_on_pub_due(state, head, &event);
}
static void publications_book_thunk_pub_in_flight(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_in_flight event; memcpy(&event, payload, sizeof event); publications_book_on_pub_in_flight(state, head, &event);
}
static void publications_book_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_pub_live(state, head, &event, tail);
}
static void publications_book_thunk_pub_failed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_pub_failed(state, head, &event, tail);
}
static void publications_book_thunk_pub_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_unknown event; memcpy(&event, payload, sizeof event); publications_book_on_pub_unknown(state, head, &event);
}
static void publications_book_thunk_pub_waits_person(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_waits_person event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_pub_waits_person(state, head, &event, tail);
}
static void publications_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rejected event; memcpy(&event, payload, sizeof event); publications_book_on_rejected(state, head, &event);
}
static void publications_book_thunk_channel_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event; memcpy(&event, payload, sizeof event); publications_book_on_channel_set(state, head, &event);
}
static void publications_book_thunk_channel_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event; memcpy(&event, payload, sizeof event); publications_book_on_channel_desc(state, head, &event);
}
static void publications_book_thunk_refusal_text(void *state, const ev_head *head, const unsigned char *payload) {
    channels_refusal_text event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_refusal_text(state, head, &event, tail);
}
static void publications_book_thunk_address(void *state, const ev_head *head, const unsigned char *payload) {
    channels_address event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_address(state, head, &event, tail);
}
static void publications_book_thunk_job_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_opened event; memcpy(&event, payload, sizeof event); publications_book_on_job_opened(state, head, &event);
}
static void publications_book_thunk_chan_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event; memcpy(&event, payload, sizeof event); publications_book_on_chan_started(state, head, &event);
}
static void publications_book_thunk_chan_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_chan_ended(state, head, &event, tail);
}
static void publications_book_thunk_chan_alert(void *state, const ev_head *head, const unsigned char *payload) {
    channels_alert event; memcpy(&event, payload, sizeof event); publications_book_on_chan_alert(state, head, &event);
}
static void publications_book_thunk_job_claimed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_claimed event; memcpy(&event, payload, sizeof event); publications_book_on_job_claimed(state, head, &event);
}
static void publications_book_thunk_lease_expired(void *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_expired event; memcpy(&event, payload, sizeof event); publications_book_on_lease_expired(state, head, &event);
}
static void publications_book_thunk_job_reported(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_reported event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_job_reported(state, head, &event, tail);
}
static void publications_book_thunk_manual_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_opened event; memcpy(&event, payload, sizeof event); publications_book_on_manual_opened(state, head, &event);
}
static void publications_book_thunk_manual_link(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_link_recorded event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; publications_book_on_manual_link(state, head, &event, tail);
}
static void publications_book_thunk_manual_closed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_closed event; memcpy(&event, payload, sizeof event); publications_book_on_manual_closed(state, head, &event);
}
static void publications_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); publications_book_on_clock_tick(state, head, &event);
}
static void publications_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); publications_book_on_clock_wake(state, head, &event);
}
static void publications_thunk_pub_due_checked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_due_wanted event; memcpy(&event, payload, sizeof event); publications_on_pub_due_checked(view, head, &event, out);
}
static void publications_thunk_pub_due(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); publications_on_pub_due(view, head, &event, out);
}
static void publications_thunk_pub_flight_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_flight_report event; memcpy(&event, payload, sizeof event); publications_on_pub_flight_report(view, head, &event, out);
}
static void publications_thunk_pub_live_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_live_report event; memcpy(&event, payload, sizeof event); publications_on_pub_live_report(view, head, &event, out);
}
static void publications_thunk_pub_failed_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_failed_report event; memcpy(&event, payload, sizeof event); publications_on_pub_failed_report(view, head, &event, out);
}
static void publications_thunk_pub_unknown_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_unknown_report event; memcpy(&event, payload, sizeof event); publications_on_pub_unknown_report(view, head, &event, out);
}
static void publications_thunk_pub_wait_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_wait_report event; memcpy(&event, payload, sizeof event); publications_on_pub_wait_report(view, head, &event, out);
}
static void publications_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); publications_on_clock_tick(view, head, &event, out);
}
static void publications_thunk_chan_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_started event; memcpy(&event, payload, sizeof event); publications_on_chan_started(view, head, &event, out);
}
static void publications_thunk_chan_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_ended event; memcpy(&event, payload, sizeof event); publications_on_chan_ended(view, head, &event, out);
}
static void publications_thunk_chan_confirmed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_confirmed event; memcpy(&event, payload, sizeof event); publications_on_chan_confirmed(view, head, &event, out);
}
static void publications_thunk_chan_alert(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_alert event; memcpy(&event, payload, sizeof event); publications_on_chan_alert(view, head, &event, out);
}
static void publications_thunk_job_claimed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_job_claimed event; memcpy(&event, payload, sizeof event); publications_on_job_claimed(view, head, &event, out);
}
static void publications_thunk_lease_expired(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_lease_expired event; memcpy(&event, payload, sizeof event); publications_on_lease_expired(view, head, &event, out);
}
static void publications_thunk_job_reported(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_job_reported event; memcpy(&event, payload, sizeof event); publications_on_job_reported(view, head, &event, out);
}
static void publications_thunk_manual_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_manual_opened event; memcpy(&event, payload, sizeof event); publications_on_manual_opened(view, head, &event, out);
}
static void publications_thunk_manual_link(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_manual_link_recorded event; memcpy(&event, payload, sizeof event); publications_on_manual_link(view, head, &event, out);
}
static void publications_thunk_manual_closed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_manual_closed event; memcpy(&event, payload, sizeof event); publications_on_manual_closed(view, head, &event, out);
}

static const ev_entry *const publications_slots[] = {
    &channels_started_entry, &channels_ended_entry, &channels_alert_entry, &channels_refusal_text_entry,
    &assist_job_opened_entry, &assist_job_claimed_entry, &assist_lease_expired_entry, &assist_job_reported_entry,
    &assist_manual_opened_entry, &assist_manual_link_recorded_entry, &assist_manual_closed_entry,
};
static const ev_emit publications_due_emits[] = {
    {.kind = EDITORIAL_PUB_DUE, .most = 1, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_flight_emits[] = {
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .most = 1, .entry = &editorial_pub_in_flight_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_live_emits[] = {
    {.kind = EDITORIAL_PUB_LIVE, .most = 1, .entry = &editorial_pub_live_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_failed_emits[] = {
    {.kind = EDITORIAL_PUB_FAILED, .most = 1, .entry = &editorial_pub_failed_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_unknown_emits[] = {
    {.kind = EDITORIAL_PUB_UNKNOWN, .most = 1, .entry = &editorial_pub_unknown_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_wait_emits[] = {
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .most = 1, .entry = &editorial_pub_waits_person_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry}};
static const ev_emit publications_wake_emits[] = {{.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit publications_tick_emits[] = {
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .most = 1, .entry = &editorial_pub_in_flight_entry},
    {.kind = EDITORIAL_PUB_LIVE, .most = 1, .entry = &editorial_pub_live_entry},
    {.kind = EDITORIAL_PUB_FAILED, .most = 1, .entry = &editorial_pub_failed_entry},
    {.kind = EDITORIAL_PUB_UNKNOWN, .most = 1, .entry = &editorial_pub_unknown_entry},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .most = 1, .entry = &editorial_pub_waits_person_entry},
    {.kind = EDITORIAL_PUB_DUE, .most = PUBLICATIONS_OFFERS_MAX, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_handler publications_handlers[] = {
    {.kind = EDITORIAL_PUB_DUE_CHECKED, .least = sizeof(editorial_pub_due_wanted), .entry = &editorial_pub_due_checked_entry,
     .handle = publications_thunk_pub_due_checked, .emits = publications_due_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .handle = publications_thunk_pub_due, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = EDITORIAL_PUB_FLIGHT_REPORT, .least = sizeof(editorial_pub_flight_report), .entry = &editorial_pub_flight_report_entry,
     .handle = publications_thunk_pub_flight_report, .emits = publications_flight_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_LIVE_REPORT, .least = sizeof(editorial_pub_live_report), .entry = &editorial_pub_live_report_entry,
     .handle = publications_thunk_pub_live_report, .emits = publications_live_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .least = sizeof(editorial_pub_failed_report), .entry = &editorial_pub_failed_report_entry,
     .handle = publications_thunk_pub_failed_report, .emits = publications_failed_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_UNKNOWN_REPORT, .least = sizeof(editorial_pub_unknown_report), .entry = &editorial_pub_unknown_report_entry,
     .handle = publications_thunk_pub_unknown_report, .emits = publications_unknown_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_WAIT_REPORT, .least = sizeof(editorial_pub_wait_report), .entry = &editorial_pub_wait_report_entry,
     .handle = publications_thunk_pub_wait_report, .emits = publications_wait_emits, .emit_count = 2},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = publications_thunk_clock_tick, .emits = publications_tick_emits, .emit_count = 7},
    {.kind = PUBLICATIONS_SLOT_CHAN_STARTED, .least = sizeof(channels_started), .entry = &channels_started_entry,
     .handle = publications_thunk_chan_started, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_CHAN_ENDED, .least = sizeof(channels_ended), .entry = &channels_ended_entry,
     .handle = publications_thunk_chan_ended, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_CONFIRMED, .least = sizeof(channels_confirmed), .entry = &channels_confirmed_entry,
     .handle = publications_thunk_chan_confirmed, .emits = publications_live_emits, .emit_count = 2},
    {.kind = PUBLICATIONS_SLOT_CHAN_ALERT, .least = sizeof(channels_alert), .entry = &channels_alert_entry,
     .handle = publications_thunk_chan_alert, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_JOB_CLAIMED, .least = sizeof(assist_job_claimed), .entry = &assist_job_claimed_entry,
     .handle = publications_thunk_job_claimed, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_LEASE_EXPIRED, .least = sizeof(assist_lease_expired), .entry = &assist_lease_expired_entry,
     .handle = publications_thunk_lease_expired, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_JOB_REPORTED, .least = sizeof(assist_job_reported), .entry = &assist_job_reported_entry,
     .handle = publications_thunk_job_reported, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_MANUAL_OPENED, .least = sizeof(assist_manual_opened), .entry = &assist_manual_opened_entry,
     .handle = publications_thunk_manual_opened, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_MANUAL_LINK, .least = sizeof(assist_manual_link_recorded), .entry = &assist_manual_link_recorded_entry,
     .handle = publications_thunk_manual_link, .emits = publications_wake_emits, .emit_count = 1},
    {.kind = PUBLICATIONS_SLOT_MANUAL_CLOSED, .least = sizeof(assist_manual_closed), .entry = &assist_manual_closed_entry,
     .handle = publications_thunk_manual_closed, .emits = publications_wake_emits, .emit_count = 1},
};
static const ev_read publications_reads[] = {
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_fold publications_book_folds[] = {
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry, .fold = publications_book_thunk_pub_due},
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .least = sizeof(editorial_pub_in_flight),
     .entry = &editorial_pub_in_flight_entry, .fold = publications_book_thunk_pub_in_flight},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live), .entry = &editorial_pub_live_entry, .fold = publications_book_thunk_pub_live},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed), .entry = &editorial_pub_failed_entry, .fold = publications_book_thunk_pub_failed},
    {.kind = EDITORIAL_PUB_UNKNOWN, .least = sizeof(editorial_pub_unknown),
     .entry = &editorial_pub_unknown_entry, .fold = publications_book_thunk_pub_unknown},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .least = sizeof(editorial_pub_waits_person),
     .entry = &editorial_pub_waits_person_entry, .fold = publications_book_thunk_pub_waits_person},
    {.kind = EDITORIAL_REJECTED, .least = sizeof(editorial_rejected), .entry = &editorial_rejected_entry, .fold = publications_book_thunk_rejected},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = publications_book_thunk_channel_set},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = publications_book_thunk_channel_desc},
    {.kind = PUBLICATIONS_SLOT_REFUSAL_TEXT, .least = sizeof(channels_refusal_text),
     .entry = &channels_refusal_text_entry, .fold = publications_book_thunk_refusal_text},
    {.kind = CHANNELS_ADDRESS, .least = sizeof(channels_address),
     .entry = &channels_address_entry, .fold = publications_book_thunk_address},
    {.kind = PUBLICATIONS_SLOT_JOB_OPENED, .least = sizeof(assist_job_opened),
     .entry = &assist_job_opened_entry, .fold = publications_book_thunk_job_opened},
    {.kind = PUBLICATIONS_SLOT_CHAN_STARTED, .least = sizeof(channels_started),
     .entry = &channels_started_entry, .fold = publications_book_thunk_chan_started},
    {.kind = PUBLICATIONS_SLOT_CHAN_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .fold = publications_book_thunk_chan_ended},
    {.kind = PUBLICATIONS_SLOT_CHAN_ALERT, .least = sizeof(channels_alert),
     .entry = &channels_alert_entry, .fold = publications_book_thunk_chan_alert},
    {.kind = PUBLICATIONS_SLOT_JOB_CLAIMED, .least = sizeof(assist_job_claimed),
     .entry = &assist_job_claimed_entry, .fold = publications_book_thunk_job_claimed},
    {.kind = PUBLICATIONS_SLOT_LEASE_EXPIRED, .least = sizeof(assist_lease_expired),
     .entry = &assist_lease_expired_entry, .fold = publications_book_thunk_lease_expired},
    {.kind = PUBLICATIONS_SLOT_JOB_REPORTED, .least = sizeof(assist_job_reported),
     .entry = &assist_job_reported_entry, .fold = publications_book_thunk_job_reported},
    {.kind = PUBLICATIONS_SLOT_MANUAL_OPENED, .least = sizeof(assist_manual_opened),
     .entry = &assist_manual_opened_entry, .fold = publications_book_thunk_manual_opened},
    {.kind = PUBLICATIONS_SLOT_MANUAL_LINK, .least = sizeof(assist_manual_link_recorded),
     .entry = &assist_manual_link_recorded_entry, .fold = publications_book_thunk_manual_link},
    {.kind = PUBLICATIONS_SLOT_MANUAL_CLOSED, .least = sizeof(assist_manual_closed),
     .entry = &assist_manual_closed_entry, .fold = publications_book_thunk_manual_closed},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = publications_book_thunk_clock_tick},
    {.kind = EDITORIAL_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = publications_book_thunk_clock_wake}};
static const ev_selector publications_selectors[] = {
    {.name = "editorial.publications", .offset = offsetof(publications_state, book),
     .bytes = sizeof(publications_book), .folds = publications_book_folds, .fold_count = 23}};
const ev_module publications_module = {
    .name = "editorial.publications", .handlers = publications_handlers, .handler_count = 18,
    .reads = publications_reads, .read_count = 5, .selectors = publications_selectors, .selector_count = 1,
    .slots = publications_slots, .slot_count = 11,
    .state_bytes = sizeof(publications_state), .scratch_bytes = sizeof(publications_desk_scratch)};
enum { READ_BOOK, READ_POSTS, READ_DRAFTING, READ_RULES, READ_FOLLOW };
const publications_book *publications_read_book(const ev_view *view) { return ev_view_state(view, READ_BOOK, sizeof(publications_book)); }
const posts_state *publications_read_posts(const ev_view *view) { return ev_view_state(view, READ_POSTS, sizeof(posts_state)); }
const drafting_state *publications_read_drafting(const ev_view *view) { return ev_view_state(view, READ_DRAFTING, sizeof(drafting_state)); }
const rules_state *publications_read_rules(const ev_view *view) { return ev_view_state(view, READ_RULES, sizeof(rules_state)); }
const pub_follow_state *publications_read_follow(const ev_view *view) { return ev_view_state(view, READ_FOLLOW, sizeof(pub_follow_state)); }
void publications_emit_pub_due(ev_out *out, const editorial_pub_due *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}
void publications_emit_pub_in_flight(ev_out *out, const editorial_pub_in_flight *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_IN_FLIGHT, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}
unsigned char *publications_emit_pub_live(ev_out *out, const editorial_pub_live *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_LIVE, EDITORIAL_PUB_LIVE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
unsigned char *publications_emit_pub_failed(ev_out *out, const editorial_pub_failed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FAILED, EDITORIAL_PUB_FAILED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
void publications_emit_pub_unknown(ev_out *out, const editorial_pub_unknown *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_UNKNOWN, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}
unsigned char *publications_emit_pub_waits_person(ev_out *out, const editorial_pub_waits_person *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_WAITS_PERSON, EDITORIAL_PUB_WAITS_PERSON_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
void publications_emit_rejected(ev_out *out, const editorial_rejected *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_REJECTED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}
