#include <limits.h>
#include <stdint.h>
#include <string.h>
#include "lib/base/core/units.h"
#include "systems/posting/editorial/publications/src/publications_glue.h"

_Static_assert(POSTING_PUB_DERIVE_NO_CALL == OUTCALL_OUTCOME_OK, "a failure without a failed call never left");

static const ev_bytes no_bytes = {.bytes = NULL, .len = 0, .reserved = 0};
static int64_t utc_of_head(const ev_head *head) { return (head == NULL || head->time_us == INT64_MIN) ? 0 : head->time_us / CORE_MICROS_PER_SECOND; }
static const publications_record *lookup_pub(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t slot = book != NULL ? publications_find_slot(book, pub_id) : PUBLICATIONS_NO_SLOT;
    return (slot != PUBLICATIONS_NO_SLOT && book->records[slot].channel == channel) ? &book->records[slot] : NULL;
}
static uint32_t find_pending(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind) {
    uint32_t cap = book->pending_count <= PUBLICATIONS_PENDING_CAP ? book->pending_count : PUBLICATIONS_PENDING_CAP;
    for (uint32_t idx = 0; idx < cap; idx++) {
        if (book->pending[idx].op_kind == op_kind && memcmp(book->pending[idx].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return idx;
    }
    return PUBLICATIONS_PENDING_CAP;
}
static bool has_pending_op(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind) {
    return find_pending(book, pub_id, op_kind) < PUBLICATIONS_PENDING_CAP;
}
void publications_clear_pending(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind) {
    if (book == NULL || book->pending_count == 0) return;
    uint32_t cap = book->pending_count <= PUBLICATIONS_PENDING_CAP ? book->pending_count : PUBLICATIONS_PENDING_CAP;
    for (uint32_t pos = 0; pos < cap; pos++) {
        if (book->pending[pos].used != 0 && book->pending[pos].op_kind == op_kind && memcmp(book->pending[pos].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) {
            for (uint32_t idx = pos; idx + 1u < cap; idx++) book->pending[idx] = book->pending[idx + 1u];
            memset(&book->pending[cap - 1u], 0, sizeof book->pending[0]); book->pending_count = cap - 1u; return;
        }
    }
}
static uint32_t place_for(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind) {
    uint32_t live = find_pending(book, pub_id, PUBLICATIONS_OP_LIVE);
    uint32_t failed = find_pending(book, pub_id, PUBLICATIONS_OP_FAILED);
    uint32_t ended = live < PUBLICATIONS_PENDING_CAP ? live : failed;
    if (op_kind == PUBLICATIONS_OP_LIVE && ended < PUBLICATIONS_PENDING_CAP) return ended;
    if (op_kind == PUBLICATIONS_OP_FAILED && ended < PUBLICATIONS_PENDING_CAP) return PUBLICATIONS_PENDING_CAP;
    return has_pending_op(book, pub_id, op_kind) ? PUBLICATIONS_PENDING_CAP : book->pending_count;
}
static char *end_room(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = publications_find_slot(book, pub_id);
    return slot < PUBLICATIONS_CAP ? book->ends[slot] : NULL;
}
static bool keep_end_text(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], ev_bytes tail) {
    char *room = end_room(book, pub_id);
    if (room == NULL) return false;
    if (tail.len > 0 && tail.bytes != NULL) memcpy(room, tail.bytes, tail.len);
    return true;
}
static publications_pending *alloc_pending(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind, ev_bytes tail) {
    uint32_t pos = place_for(book, pub_id, op_kind); uint16_t copy_len = 0; publications_pending *slot;
    uint32_t max_tail = op_kind == PUBLICATIONS_OP_LIVE ? EDITORIAL_LIVE_TAIL_MAX : EDITORIAL_URL_MAX;
    bool ended = op_kind == PUBLICATIONS_OP_LIVE || op_kind == PUBLICATIONS_OP_FAILED;
    if (pos >= PUBLICATIONS_PENDING_CAP || tail.len > max_tail) return NULL;
    if (ended && !keep_end_text(book, pub_id, tail)) return NULL;
    slot = &book->pending[pos]; memset(slot, 0, sizeof *slot);
    memcpy(slot->pub_id, pub_id, EDITORIAL_ID_BYTES); memcpy(&copy_len, &tail.len, sizeof copy_len);
    slot->op_kind = op_kind; slot->tail_len = copy_len; slot->used = 1u;
    if (pos == book->pending_count) book->pending_count = pos + 1u;
    return slot;
}
void publications_queue_desk_check(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    publications_pending *slot;
    if (book == NULL || pub_id == NULL) return;
    slot = alloc_pending(book, pub_id, PUBLICATIONS_OP_DESK_CHECK, no_bytes);
    if (slot != NULL) slot->channel = channel;
}
static uint32_t find_job_slot(const publications_book *book, const uint8_t job_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t pos = 0; pos < PUBLICATIONS_JOB_LINKS_CAP; pos++) {
        if (book->jobs[pos].used != 0 && memcmp(book->jobs[pos].job_id, job_id, EDITORIAL_ID_BYTES) == 0) return pos;
    }
    return PUBLICATIONS_JOB_LINKS_CAP;
}
static uint32_t free_job_slot(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pos = book->job_head % PUBLICATIONS_JOB_LINKS_CAP;
    for (uint32_t tried = 0; tried < PUBLICATIONS_JOB_LINKS_CAP; tried++) {
        const publications_job_link *link = &book->jobs[pos];
        const publications_record *rec = link->used != 0 ? lookup_pub(book, link->pub_id, link->channel) : NULL;
        if (rec == NULL || rec->state != EDITORIAL_PUB_DUE_STATE || memcmp(link->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) break;
        pos = (pos + 1u) % PUBLICATIONS_JOB_LINKS_CAP;
    }
    book->job_head = (pos + 1u) % PUBLICATIONS_JOB_LINKS_CAP;
    return pos;
}
static ev_bytes find_refusal(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint32_t call) {
    const publications_refusal *fallback = NULL;
    for (uint32_t pos = 0; pos < PUBLICATIONS_REFUSALS_CAP; pos++) {
        const publications_refusal *row = &book->refusals[pos];
        if (row->used == 0 || row->channel != channel || row->text_bytes > PUBLICATIONS_REFUSAL_TEXT_MAX) continue;
        if (memcmp(row->pub_id, pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (row->call == call) return (ev_bytes){(const unsigned char *)row->text, row->text_bytes, 0};
        fallback = row;
    }
    return fallback != NULL ? (ev_bytes){(const unsigned char *)fallback->text, fallback->text_bytes, 0} : no_bytes;
}
void publications_book_on_refusal_text(void *state, const ev_head *head, const channels_refusal_text *event, ev_bytes tail) {
    publications_book *book = state; (void)head;
    if (book == NULL || event == NULL || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return;
    if (event->text_bytes == 0 || event->text_bytes > PUBLICATIONS_REFUSAL_TEXT_MAX || event->text_bytes != tail.len || tail.bytes == NULL) return;
    uint32_t idx = book->refusal_head % PUBLICATIONS_REFUSALS_CAP;
    book->refusal_head = (idx + 1u) % PUBLICATIONS_REFUSALS_CAP;
    book->refusals[idx] = (publications_refusal){.call = event->call, .channel = event->channel, .text_bytes = event->text_bytes, .used = 1u};
    memcpy(book->refusals[idx].pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(book->refusals[idx].text, tail.bytes, event->text_bytes);
}
void publications_book_on_job_opened(void *state, const ev_head *head, const assist_job_opened *event) {
    publications_book *book = state; (void)head;
    if (book == NULL || event == NULL || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return;
    uint32_t idx = find_job_slot(book, event->job_id);
    if (idx == PUBLICATIONS_JOB_LINKS_CAP) idx = free_job_slot(book, event->pub_id);
    book->jobs[idx] = (publications_job_link){.channel = event->channel, .used = 1u};
    memcpy(book->jobs[idx].job_id, event->job_id, EDITORIAL_ID_BYTES); memcpy(book->jobs[idx].pub_id, event->pub_id, EDITORIAL_ID_BYTES);
}
void publications_book_on_chan_started(void *state, const ev_head *head, const channels_started *event) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot;
    if (rec == NULL || rec->state != EDITORIAL_PUB_DUE_STATE || rec->mode != EDITORIAL_MODE_API) return;
    publications_offer_taken(book, event->pub_id, event->channel);
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_FLIGHT, no_bytes);
    if (slot == NULL) return;
    slot->call_seq = head->seq; slot->call = event->call; slot->attempt = event->attempt > 0 ? event->attempt : 1u;
    slot->channel = event->channel; slot->actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM;
}
static publications_pending *queue_chan_refused(publications_book *book, const channels_ended *event) {
    ev_bytes err = find_refusal(book, event->pub_id, event->channel, event->call);
    return alloc_pending(book, event->pub_id, PUBLICATIONS_OP_FAILED, err);
}
static ev_bytes live_address_of(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                uint8_t channel) {
    channels_address_slice slice = publications_address_get(&book->address_cache, pub_id, channel);
    if (slice.found == 0) return no_bytes;
    return (ev_bytes){.bytes = slice.url, .len = slice.bytes, .reserved = 0};
}

static void fill_chan_live(publications_book *book, publications_pending *slot, ev_bytes tail, ev_bytes url) {
    posting_pub_slice tail_slice = {tail.bytes, tail.len};
    posting_pub_slice url_slice = {url.bytes, url.len};
    posting_pub_fill_chan_live(slot, end_room(book, slot->pub_id), tail_slice, url_slice);
}

static publications_pending *queue_chan_live(publications_book *book, const channels_ended *event, ev_bytes tail) {
    ev_bytes url = live_address_of(book, event->pub_id, event->channel); publications_pending *slot;
    uint32_t total = tail.len + url.len;
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->remote_id_bytes != tail.len) return NULL;
    if (url.len > EDITORIAL_URL_MAX || total > EDITORIAL_LIVE_TAIL_MAX) return NULL;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_LIVE, no_bytes);
    if (slot == NULL) return NULL;
    fill_chan_live(book, slot, tail, url); return slot;
}

static publications_pending *queue_chan_ended(publications_book *book, const channels_ended *event, ev_bytes tail) {
    publications_pending *slot = NULL;
    if (event->result == CHANNELS_RESULT_LIVE) {
        slot = queue_chan_live(book, event, tail);
    } else if (event->result == CHANNELS_RESULT_CONTENT_REFUSED) {
        slot = queue_chan_refused(book, event);
    } else if (event->result == CHANNELS_RESULT_UNKNOWN) {
        slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_UNKNOWN, no_bytes);
        if (slot != NULL) slot->reason = event->reason != 0 ? event->reason : EDITORIAL_UNKNOWN_LOST;
    }
    return slot;
}
static bool ends_a_lost_send(const channels_ended *event) {
    if (event->result == CHANNELS_RESULT_LIVE) return true;
    return event->result == CHANNELS_RESULT_CONTENT_REFUSED && event->operation != CHANNELS_OP_SEND && event->operation != CHANNELS_OP_PUBLISH_STEP;
}
static bool chan_ended_applies(const publications_book *book, const publications_record *rec,
                               const channels_ended *event) {
    if (rec->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    if (rec->state == EDITORIAL_PUB_DUE_STATE && event->result == CHANNELS_RESULT_CONTENT_REFUSED && event->call == 0u) return true;
    if (has_pending_op(book, event->pub_id, PUBLICATIONS_OP_FLIGHT)) return true;
    return rec->state == EDITORIAL_PUB_UNKNOWN_STATE && ends_a_lost_send(event);
}
static void note_answered_number(publications_book *book, const publications_record *rec, const channels_ended *event) {
    if (event->operation != CHANNELS_OP_SEND || event->result != CHANNELS_RESULT_LIVE || event->remote_id_bytes == 0 || rec->due_utc == 0) return;
    if (rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE && !has_pending_op(book, event->pub_id, PUBLICATIONS_OP_FLIGHT)) return;
    book->records[publications_find_slot(book, event->pub_id)].is_number_answered = 1u;
}
void publications_book_on_chan_ended(void *state, const ev_head *head, const channels_ended *event, ev_bytes tail) {
    publications_book *book = state;
    const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot;
    if (publications_offer_room(book, event)) return;
    if (rec == NULL || !chan_ended_applies(book, rec, event)) return;
    slot = queue_chan_ended(book, event, tail);
    publications_offer_ended(book, event);
    if (slot == NULL) return;
    note_answered_number(book, rec, event);
    slot->time_utc = utc_of_head(head); slot->call_seq = head->seq; slot->http_status = event->http_status;
    slot->channel = event->channel; slot->outcome = event->outcall_outcome; slot->actor = EDITORIAL_PUB_ACTOR_SYSTEM;
}
void publications_book_on_chan_alert(void *state, const ev_head *head, const channels_alert *event) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot;
    if (event->reason != CHANNELS_ALERT_UNKNOWN_GAVE_UP || rec == NULL) return;
    if (rec->state != EDITORIAL_PUB_UNKNOWN_STATE && !has_pending_op(book, event->pub_id, PUBLICATIONS_OP_UNKNOWN)) return;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_WAIT, no_bytes);
    if (slot == NULL) return;
    slot->call_seq = head->seq; slot->channel = event->channel; slot->reason = EDITORIAL_WAIT_UNKNOWN;
}
void publications_book_on_job_claimed(void *state, const ev_head *head, const assist_job_claimed *event) {
    publications_book *book = state; uint32_t idx = book != NULL ? find_job_slot(book, event->job_id) : PUBLICATIONS_JOB_LINKS_CAP;
    const publications_record *rec = idx < PUBLICATIONS_JOB_LINKS_CAP ? lookup_pub(book, book->jobs[idx].pub_id, book->jobs[idx].channel) : NULL;
    publications_pending *slot; (void)head;
    if (rec == NULL || rec->state != EDITORIAL_PUB_DUE_STATE || rec->mode != EDITORIAL_MODE_DESK) return;
    slot = alloc_pending(book, book->jobs[idx].pub_id, PUBLICATIONS_OP_FLIGHT, no_bytes);
    if (slot == NULL) return;
    slot->deadline_utc = event->lease_end_utc; slot->call_seq = event->lease_seq;
    slot->attempt = rec->attempt > 0 ? rec->attempt : 1u; slot->channel = book->jobs[idx].channel; slot->actor = EDITORIAL_FLIGHT_ACTOR_WORKER;
}
void publications_book_on_lease_expired(void *state, const ev_head *head, const assist_lease_expired *event) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot; (void)head;
    if (rec == NULL || rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_UNKNOWN, no_bytes);
    if (slot == NULL) return;
    slot->time_utc = event->expired_utc; slot->call_seq = event->lease_seq;
    slot->channel = event->channel; slot->reason = EDITORIAL_UNKNOWN_LEASE_EXPIRED;
}
static uint8_t stop_wait_reason(uint8_t stop_reason) {
    if (stop_reason == ASSIST_STOP_SIGNIN) return EDITORIAL_WAIT_AUTH_FAILED;
    return stop_reason == ASSIST_STOP_BLOCKER ? EDITORIAL_WAIT_CHALLENGE : EDITORIAL_WAIT_UNKNOWN;
}
static publications_pending *queue_job_fail(publications_book *book, const assist_job_reported *event) {
    publications_pending *slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_FAILED, no_bytes);
    if (slot == NULL) return NULL;
    slot->retryable = event->submitted == 0 ? 1u : 0u;
    slot->actor = event->result == ASSIST_RESULT_FAILED ? EDITORIAL_PUB_ACTOR_WORKER : EDITORIAL_PUB_ACTOR_SYSTEM;
    return slot;
}
static publications_pending *queue_job_live(publications_book *book, const assist_job_reported *event, ev_bytes tail) {
    ev_bytes url = {tail.bytes != NULL ? tail.bytes + event->evidence_bytes : NULL, event->url_bytes, 0};
    publications_pending *slot;
    if (event->url_bytes > EDITORIAL_URL_MAX) return NULL;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_LIVE, url);
    if (slot != NULL) { slot->actor = EDITORIAL_PUB_ACTOR_WORKER; slot->confirmed = event->evidence_count > 0 ? 1u : 0u; slot->url_bytes = slot->tail_len; }
    return slot;
}
static publications_pending *queue_job_reported(publications_book *book, const assist_job_reported *event,
                                                ev_bytes tail) {
    publications_pending *slot = NULL;
    if (event->result == ASSIST_RESULT_LIVE) return queue_job_live(book, event, tail);
    if (event->result == ASSIST_RESULT_FAILED || (event->result == ASSIST_RESULT_STOPPED && event->submitted == 0)) {
        return queue_job_fail(book, event);
    }
    if (event->result == ASSIST_RESULT_UNKNOWN) {
        slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_UNKNOWN, no_bytes);
        if (slot != NULL) slot->reason = EDITORIAL_UNKNOWN_LOST;
    } else if (event->result == ASSIST_RESULT_STOPPED) {
        slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_WAIT, no_bytes);
        if (slot != NULL) slot->reason = stop_wait_reason(event->stop_reason);
    }
    return slot;
}
void publications_book_on_job_reported(void *state, const ev_head *head, const assist_job_reported *event,
                                       ev_bytes tail) {
    publications_book *book = state;
    const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot;
    if (rec == NULL || (uint32_t)event->evidence_bytes + event->url_bytes != tail.len) return;
    if (rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE && !has_pending_op(book, event->pub_id, PUBLICATIONS_OP_FLIGHT)) return;
    slot = queue_job_reported(book, event, tail);
    if (slot != NULL) { slot->time_utc = utc_of_head(head); slot->call_seq = event->lease_seq; slot->channel = event->channel; }
}
void publications_book_on_manual_opened(void *state, const ev_head *head, const assist_manual_opened *event) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot;
    if (rec == NULL || rec->state != EDITORIAL_PUB_DUE_STATE || rec->mode != EDITORIAL_MODE_MANUAL) return;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_WAIT, no_bytes);
    if (slot == NULL) return;
    slot->call_seq = head->seq; slot->channel = event->channel; slot->reason = EDITORIAL_WAIT_MANUAL;
}
void publications_book_on_manual_link(void *state, const ev_head *head, const assist_manual_link_recorded *event, ev_bytes tail) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot; (void)head;
    if (rec == NULL || event->url_bytes > EDITORIAL_URL_MAX || event->url_bytes != tail.len) return;
    if (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE && rec->state != EDITORIAL_PUB_LIVE_STATE &&
        !has_pending_op(book, event->pub_id, PUBLICATIONS_OP_WAIT)) return;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_LIVE, tail);
    if (slot == NULL) return;
    slot->time_utc = event->recorded_utc; slot->person = event->person; slot->channel = event->channel; slot->actor = EDITORIAL_PUB_ACTOR_PERSON;
    slot->url_bytes = slot->tail_len;
}
void publications_book_on_manual_closed(void *state, const ev_head *head, const assist_manual_closed *event) {
    publications_book *book = state; const publications_record *rec = lookup_pub(book, event->pub_id, event->channel);
    publications_pending *slot; (void)head;
    if (rec == NULL || (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE && !has_pending_op(book, event->pub_id, PUBLICATIONS_OP_WAIT))) return;
    slot = alloc_pending(book, event->pub_id, PUBLICATIONS_OP_FAILED, no_bytes);
    if (slot == NULL) return;
    slot->person = event->person; slot->channel = event->channel; slot->actor = EDITORIAL_PUB_ACTOR_PERSON;
}
void publications_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    publications_book *book = state; (void)head; (void)event;
    if (book == NULL) return;
    book->wake_s = 0;
    publications_offer_tick(book);
    if (book->pending_count > 0 && book->pending[0].op_kind == PUBLICATIONS_OP_DESK_CHECK) {
        publications_clear_pending(book, book->pending[0].pub_id, PUBLICATIONS_OP_DESK_CHECK);
    }
}
void publications_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    publications_book *book = state; (void)head; if (book != NULL && event != NULL) book->wake_s = clockwake_fold(book->wake_s, event);
}
static void wake_for_pending(const ev_view *view, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    if (book != NULL) clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, (clockwake_need){.seconds = 1u, .data_time = false}, book->wake_s);
}
void publications_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out) {
    (void)head; if (event != NULL && event->mode == EDITORIAL_MODE_DESK) wake_for_pending(view, out);
}
void publications_on_chan_started(const ev_view *view, const ev_head *head, const channels_started *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_chan_alert(const ev_view *view, const ev_head *head, const channels_alert *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_job_claimed(const ev_view *view, const ev_head *head, const assist_job_claimed *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_lease_expired(const ev_view *view, const ev_head *head, const assist_lease_expired *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_job_reported(const ev_view *view, const ev_head *head, const assist_job_reported *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_manual_opened(const ev_view *view, const ev_head *head, const assist_manual_opened *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_manual_link(const ev_view *view, const ev_head *head, const assist_manual_link_recorded *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
void publications_on_manual_closed(const ev_view *view, const ev_head *head, const assist_manual_closed *event, ev_out *out) {
    (void)head; (void)event; wake_for_pending(view, out);
}
static core_str_t edited_action_remote(const publications_book *book, const publications_record *rec,
                                       const pub_follow_action *action) {
    const publications_record *old = lookup_pub(book, action->old_pub_id, rec->channel);
    core_str_t stored = old == NULL ? (core_str_t){NULL, 0} : publications_remote_id(book, old);
    if (old != NULL && stored.len != 0 && memcmp(old->post_id, rec->post_id, EDITORIAL_ID_BYTES) == 0) return stored;
    if (action->remote_id_bytes > 0 && action->remote_id_bytes <= EDITORIAL_REMOTE_ID_MAX) {
        return (core_str_t){action->remote_id, action->remote_id_bytes};
    }
    return (core_str_t){NULL, 0};
}
static core_str_t edited_remote_of(const publications_book *book, const pub_follow_state *follow,
                                   const publications_pending *item) {
    const publications_record *rec = lookup_pub(book, item->pub_id, item->channel);
    const pub_follow_action *action = follow == NULL ? NULL : pub_follow_action_for(follow, item->pub_id, item->channel);
    if (rec == NULL || rec->due_utc != 0 || action == NULL) return (core_str_t){NULL, 0};
    if (action->operation != EDITORIAL_FOLLOW_OP_EDIT || memcmp(action->post_id, rec->post_id, EDITORIAL_ID_BYTES) != 0) {
        return (core_str_t){NULL, 0};
    }
    return edited_action_remote(book, rec, action);
}
static core_str_t live_fallback_remote(const publications_book *book, const pub_follow_state *follow,
                                       const publications_pending *item) {
    uint16_t url_len = item->url_bytes <= item->tail_len ? item->url_bytes : 0;
    core_str_t extra;
    if (item->actor != EDITORIAL_PUB_ACTOR_SYSTEM || posting_pub_pending_remote_len(item, url_len) != 0) {
        return (core_str_t){NULL, 0};
    }
    extra = edited_remote_of(book, follow, item);
    if (extra.ptr == NULL || extra.len == 0 || extra.len > EDITORIAL_REMOTE_ID_MAX) return (core_str_t){NULL, 0};
    return extra;
}
static unsigned char *reserve_live_tail(ev_out *out, const publications_pending *item, core_str_t extra) {
    editorial_pub_live live = {.live_utc = item->time_utc, .person = item->person, .channel = item->channel,
                               .actor = item->actor, .confirmed = item->confirmed};
    uint16_t url_len = item->url_bytes <= item->tail_len ? item->url_bytes : 0; uint16_t remote_len = 0;
    if (item->actor == EDITORIAL_PUB_ACTOR_SYSTEM) remote_len = posting_pub_pending_remote_len(item, url_len);
    else url_len = item->tail_len;
    if (extra.len > 0) memcpy(&remote_len, &extra.len, sizeof remote_len);
    if ((uint32_t)remote_len + url_len > EDITORIAL_LIVE_TAIL_MAX) url_len = 0;
    live.remote_id_bytes = remote_len; live.url_bytes = url_len;
    memcpy(live.pub_id, item->pub_id, EDITORIAL_ID_BYTES);
    return publications_emit_pub_live(out, &live, (uint32_t)remote_len + url_len);
}
static unsigned char *reserve_pending_tail(ev_out *out, const publications_pending *item, core_str_t extra) {
    if (item->op_kind == PUBLICATIONS_OP_LIVE) return reserve_live_tail(out, item, extra);
    if (item->op_kind == PUBLICATIONS_OP_FAILED) {
        editorial_pub_failed failed = {.person = item->person, .http_status = item->http_status, .error_bytes = item->tail_len,
                                       .channel = item->channel, .outcome = item->outcome, .actor = item->actor, .retryable = item->retryable};
        memcpy(failed.pub_id, item->pub_id, EDITORIAL_ID_BYTES); return publications_emit_pub_failed(out, &failed, item->tail_len);
    }
    editorial_pub_waits_person wait = {.call_seq = item->call_seq, .note_bytes = item->tail_len,
                                       .channel = item->channel, .reason = item->reason};
    memcpy(wait.pub_id, item->pub_id, EDITORIAL_ID_BYTES); return publications_emit_pub_waits_person(out, &wait, item->tail_len);
}
static void copy_live_tail(unsigned char *dst, const publications_book *book, const publications_pending *item,
                           core_str_t extra) {
    uint32_t slot = publications_find_slot(book, item->pub_id);
    uint16_t url_len = item->url_bytes <= item->tail_len ? item->url_bytes : 0;
    if (extra.len > 0) {
        memcpy(dst, extra.ptr, extra.len);
        if ((uint32_t)extra.len + url_len > EDITORIAL_LIVE_TAIL_MAX) url_len = 0;
        if (url_len == 0) return;
        if (slot < PUBLICATIONS_CAP) memcpy(dst + extra.len, book->ends[slot], url_len);
        else memset(dst + extra.len, 0, url_len);
        return;
    }
    if (slot < PUBLICATIONS_CAP) memcpy(dst, book->ends[slot], item->tail_len);
    else if (item->tail_len > 0) memset(dst, 0, item->tail_len);
}
static void emit_pending_tail(ev_out *out, const publications_book *book, const pub_follow_state *follow,
                              const publications_pending *item) {
    core_str_t extra = item->op_kind == PUBLICATIONS_OP_LIVE ? live_fallback_remote(book, follow, item) : (core_str_t){NULL, 0};
    unsigned char *dst = item->tail_len <= EDITORIAL_LIVE_TAIL_MAX ? reserve_pending_tail(out, item, extra) : NULL;
    if (dst == NULL) return;
    copy_live_tail(dst, book, item, extra);
    ev_commit(out);
}
static void emit_pending_item(ev_out *out, const publications_book *book, const pub_follow_state *follow,
                              const publications_pending *item) {
    if (item->op_kind == PUBLICATIONS_OP_FLIGHT) {
        editorial_pub_in_flight flight = {.call_seq = item->call_seq, .deadline_utc = item->deadline_utc,
                                          .call = item->call, .attempt = item->attempt,
                                          .channel = item->channel, .actor = item->actor};
        memcpy(flight.pub_id, item->pub_id, EDITORIAL_ID_BYTES);
        publications_emit_pub_in_flight(out, &flight);
    } else if (item->op_kind == PUBLICATIONS_OP_UNKNOWN) {
        editorial_pub_unknown unknown = {.call_seq = item->call_seq, .next_check_utc = item->time_utc,
                                         .http_status = item->http_status, .channel = item->channel,
                                         .reason = item->reason};
        memcpy(unknown.pub_id, item->pub_id, EDITORIAL_ID_BYTES);
        publications_emit_pub_unknown(out, &unknown);
    } else if (item->op_kind == PUBLICATIONS_OP_LIVE || item->op_kind == PUBLICATIONS_OP_FAILED ||
               item->op_kind == PUBLICATIONS_OP_WAIT) {
        emit_pending_tail(out, book, follow, item);
    }
}
static void emit_desk_wait(ev_out *out, const publications_record *rec, publications_desk_scratch *room, uint8_t images) {
    size_t nlen = posting_desk_json_format_wait_note(&room->desk_result, images, room->note, sizeof room->note);
    uint16_t note_bytes = 0u;
    editorial_pub_waits_person wait;
    unsigned char *dst;
    if (nlen > EDITORIAL_NOTE_MAX) nlen = EDITORIAL_NOTE_MAX;
    memcpy(&note_bytes, &nlen, sizeof note_bytes);
    wait = (editorial_pub_waits_person){.note_bytes = note_bytes, .channel = rec->channel, .reason = EDITORIAL_WAIT_DESK_CONTENT};
    memcpy(wait.pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    dst = publications_emit_pub_waits_person(out, &wait, note_bytes);
    if (dst == NULL) return;
    if (note_bytes > 0u) memcpy(dst, room->note, note_bytes);
    ev_commit(out);
}
static void emit_desk_check(const ev_view *view, ev_out *out, const publications_pending *item) {
    uint32_t scratch_bytes = 0u;
    publications_desk_scratch *room = ev_scratch(out, &scratch_bytes);
    const publications_record *rec = lookup_pub(publications_read_book(view), item->pub_id, item->channel);
    publications_desk_sources src;
    uint8_t images = 0u;
    if (room == NULL || scratch_bytes < sizeof *room || rec == NULL) return;
    if (rec->state != EDITORIAL_PUB_DUE_STATE || rec->mode != EDITORIAL_MODE_DESK) return;
    src = (publications_desk_sources){.posts = publications_read_posts(view), .drafting = publications_read_drafting(view),
                                      .rules = publications_read_rules(view), .work = room->work, .work_cap = sizeof room->work,
                                      .tickets = room->tickets};
    if (!publications_check_desk_post(&src, rec->post_id, &room->desk_result, &images)) return;
    if (images == 0u && room->desk_result.status != POSTING_DESK_JSON_UNTYPEABLE &&
        room->desk_result.status != POSTING_DESK_JSON_TOO_LONG) return;
    emit_desk_wait(out, rec, room, images);
}
void publications_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    clockwake_need need = {.seconds = 0, .data_time = false}; (void)head;
    if (book == NULL) return;
    if (publications_offer_again(book, out) > PUBLICATIONS_OFFERS_MAX) need.seconds = 1u;
    if (book->pending_count > 0 && book->pending[0].used != 0) {
        if (book->pending[0].op_kind == PUBLICATIONS_OP_DESK_CHECK) emit_desk_check(view, out, &book->pending[0]);
        else emit_pending_item(out, book, publications_read_follow(view), &book->pending[0]);
        if (book->pending_count > 1u) need.seconds = 1u;
    }
    clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, need, event);
}
