#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static void fill_ready(const reviews_answer_item *item, sources_message_ready *ready) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->ext_id_hash, item->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(ready->thread_key_hash, item->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(ready->text_hash, item->text_hash, SOURCES_HASH_BYTES);
    memcpy(ready->sender_hash, item->sender_hash, SOURCES_HASH_BYTES);
    ready->text_bytes = item->text_bytes;
    ready->channel = SOURCES_CHANNEL_REVIEWS;
}

static void fill_span(const reviews_in_parse_work *work, const reviews_answer_item *item,
                      sources_text_span *span) {
    memset(span, 0, sizeof *span);
    memcpy(span->ext_id_hash, item->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(span->text_hash, item->text_hash, SOURCES_HASH_BYTES);
    memcpy(span->blob_hash, work->blob_hash, SOURCES_HASH_BYTES);
    span->received_utc = item->updated.utc;
    span->offset = item->text_offset;
    span->raw_bytes = item->text_raw_bytes;
    span->text_bytes = item->text_bytes;
    span->in_blob = work->in_blob;
    span->channel = SOURCES_CHANNEL_REVIEWS;
}

static void fill_recipient(const reviews_answer_item *item, sources_recipient_blob *recipient) {
    memset(recipient, 0, sizeof *recipient);
    memcpy(recipient->thread_key_hash, item->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(recipient->recipient_mark_hash, item->sender_hash, SOURCES_HASH_BYTES);
    memcpy(recipient->blob_hash, item->recipient_hash, SOURCES_HASH_BYTES);
    recipient->blob_bytes = item->recipient_bytes;
    recipient->channel = SOURCES_CHANNEL_REVIEWS;
}

static void fill_seen(const reviews_answer_item *item, sources_review_seen *seen) {
    memset(seen, 0, sizeof *seen);
    memcpy(seen->thread_key_hash, item->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(seen->ext_id_hash, item->ext_id_hash, SOURCES_HASH_BYTES);
    seen->created_utc = item->created.utc;
    seen->updated_utc = item->updated.utc;
    seen->stars = item->stars;
    seen->has_reply = item->has_reply;
    seen->channel = SOURCES_CHANNEL_REVIEWS;
}

static void stage_answer_item(reviews_in_parse_work *work) {
    const reviews_answer_item *item = &work->answer.item;
    uint16_t slot = work->answer.sum.accepted - 1U;
    fill_ready(item, &work->ready[slot]);
    fill_span(work, item, &work->span[slot]);
    fill_seen(item, &work->seen[slot]);
    fill_recipient(item, &work->recipient[slot]);
    work->has_recipient[slot] = item->has_recipient;
}

static core_str_t read_answer_body(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *body;
    if (event->in_blob != 0) {
        body = ev_view_blob(view, event->blob_hash, &bytes);
        return body == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)body, bytes};
    }
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    body = ev_view_tail(view, &bytes);
    if (body == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)body, event->body_bytes};
}

static void init_cutoff(const reviews_in_poll *poll, int64_t now_utc, reviews_in_parse_work *work) {
    int64_t window_s = (int64_t)reviews_in_effective_cold_days(poll) * REVIEWS_IN_SECONDS_PER_DAY;
    work->has_base_mark = poll->poll_base_set;
    work->answer.cutoff.utc = poll->poll_base_set != 0 ? poll->poll_base_utc
                                                       : (now_utc > window_s ? now_utc - window_s : 0);
    work->answer.cutoff.nanos = poll->poll_base_set != 0 ? poll->poll_base_nanos : 0;
}

static void copy_target(const reviews_in_poll *poll, reviews_in_parse_work *work) {
    work->answer.has_target = poll->has_target;
    work->answer.target_account_bytes = poll->account_bytes;
    work->answer.target_location_bytes = poll->location_bytes;
    if (work->answer.has_target != 0U) {
        memcpy(work->answer.target_account, poll->account, poll->account_bytes);
        memcpy(work->answer.target_location, poll->location, poll->location_bytes);
    }
}

static void init_work(const reviews_in_poll *poll, const ev_head *head,
                      const outcall_answered *event, reviews_in_parse_work *work) {
    int64_t now_utc = head->time_us > 0 ? head->time_us / CORE_MICROS_PER_SECOND : 0;
    memset(work, 0, sizeof *work);
    work->call = poll->call;
    work->page_index = poll->page_index >= 1 ? poll->page_index : 1U;
    work->now_utc = now_utc;
    work->go_seq = event->go_seq;
    work->event_retry_s = event->retry_after_s;
    work->captured = event->captured;
    work->status = event->status;
    work->outcome = event->outcome;
    work->exchanged = event->exchanged;
    work->in_blob = event->in_blob != 0 ? 1U : 0U;
    work->refreshed = poll->refreshed;
    copy_target(poll, work);
    if (work->in_blob != 0) memcpy(work->blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
    init_cutoff(poll, now_utc, work);
}

static bool matches_active_go(const reviews_in_poll *poll, const outcall_answered *event) {
    return poll->in_flight != 0 && poll->go_active != 0 && event->go_seq == poll->go_seq;
}

static bool parse_answer_items(reviews_in_parse_work *work, core_str_t body) {
    if (body.ptr == NULL || !reviews_answer_parse_begin(&work->answer, body)) return false;
    for (;;) {
        uint8_t step = reviews_answer_parse_step(&work->answer, body);
        if (step == REVIEWS_ANSWER_STEP_DONE) return true;
        if (step != REVIEWS_ANSWER_STEP_ITEM) return false;
        stage_answer_item(work);
    }
}

static void handle_list_answer(const reviews_in_poll *poll, core_str_t body,
                               reviews_in_parse_work *work, ev_out *out) {
    if (!parse_answer_items(work, body)) work->answer.sum.has_error = 1;
    memset(work->answer.reader.text, 0, sizeof work->answer.reader.text);
    reviews_in_finish_list(poll, work, out);
}

void reviews_in_on_outcall_answered(const ev_view *view, const ev_head *head,
                                    const outcall_answered *event, ev_out *out) {
    const reviews_in_poll *poll = reviews_in_read_poll(view);
    uint32_t room_bytes = 0;
    reviews_in_parse_work *work = ev_scratch(out, &room_bytes);
    if (poll == NULL || head == NULL || event == NULL || work == NULL) return;
    if (room_bytes < sizeof *work || !matches_active_go(poll, event)) return;
    init_work(poll, head, event, work);
    if (poll->refresh_pending != 0) {
        reviews_in_finish_refresh(poll, work, out);
        return;
    }
    if (event->outcome != REVIEWS_IN_DRIVER_ANSWERED) {
        reviews_in_finish_driver_error(poll, work, out);
        return;
    }
    handle_list_answer(poll, read_answer_body(view, event), work, out);
}
