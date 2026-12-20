#include <string.h>

#include "lib/fmt/pct/pct.h"
#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static void fill_ready(const reviews_in_item *item, sources_message_ready *ready) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->ext_id_hash, item->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(ready->thread_key_hash, item->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(ready->text_hash, item->text_hash, SOURCES_HASH_BYTES);
    memcpy(ready->sender_hash, item->sender_hash, SOURCES_HASH_BYTES);
    ready->text_bytes = item->text_bytes;
    ready->channel = SOURCES_CHANNEL_REVIEWS;
}

static void fill_span(const reviews_in_parse_work *work, const reviews_in_item *item, sources_text_span *span) {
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

static void fill_seen(const reviews_in_item *item, sources_review_seen *seen) {
    memset(seen, 0, sizeof *seen);
    memcpy(seen->thread_key_hash, item->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(seen->ext_id_hash, item->ext_id_hash, SOURCES_HASH_BYTES);
    seen->created_utc = item->created.utc;
    seen->updated_utc = item->updated.utc;
    seen->stars = item->stars;
    seen->has_reply = item->has_reply;
    seen->channel = SOURCES_CHANNEL_REVIEWS;
}

static void record_newest(reviews_in_parse_sum *sum, const reviews_in_stamp *stamp) {
    if (sum->has_newest == 0 || reviews_in_stamp_cmp(stamp, &sum->newest) > 0) {
        sum->newest = *stamp;
        sum->has_newest = 1;
    }
}

static void stage_item(reviews_in_parse_work *work, uint8_t item_rc) {
    uint16_t slot = work->sum.accepted;
    if (slot >= SOURCES_REVIEWS_PAGE_SIZE) {
        work->sum.dropped = reviews_in_sat_add(work->sum.dropped, 1);
        return;
    }
    if (item_rc == REVIEWS_IN_ITEM_NO_TEXT) work->sum.no_text = reviews_in_sat_add(work->sum.no_text, 1);
    fill_ready(&work->item, &work->ready[slot]);
    fill_span(work, &work->item, &work->span[slot]);
    fill_seen(&work->item, &work->seen[slot]);
    work->sum.accepted = reviews_in_sat_add(slot, 1);
}

static bool parse_reviews_array(reviews_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ || work->sum.reviews >= SOURCES_REVIEWS_PAGE_SIZE) return false;
        uint8_t item_rc = reviews_in_parse_item(&work->reader, body, &work->item);
        if (item_rc == REVIEWS_IN_ITEM_BAD) return false;
        work->sum.reviews = reviews_in_sat_add(work->sum.reviews, 1);
        if (work->sum.hit_cutoff != 0 || reviews_in_stamp_cmp(&work->item.updated, &work->cutoff) <= 0) {
            work->sum.hit_cutoff = 1;
            work->sum.dropped = reviews_in_sat_add(work->sum.dropped, 1);
            continue;
        }
        record_newest(&work->sum, &work->item.updated);
        stage_item(work, item_rc);
    }
}

static bool parse_error_obj(reviews_in_parse_work *work) {
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        bool is_code = reviews_in_key_is(&work->reader.tok, "code");
        kind = reviews_in_next_tok(&work->reader);
        if (is_code) {
            uint64_t code = 0;
            if (!reviews_in_read_u64(&work->reader, kind, OUTCALL_STATUS_MAX, &code)) return false;
            memcpy(&work->sum.error_code, &code, sizeof work->sum.error_code);
        } else if (!reviews_in_skip_value(&work->reader, kind)) {
            return false;
        }
    }
}

static bool parse_next_token(reviews_in_parse_work *work, jpull_kind_t kind) {
    core_str_t text;
    core_buf_t enc_buf;
    size_t enc_len;
    if (!reviews_in_read_str(&work->reader, kind, &text)) return false;
    if (text.len == 0) return true;
    if (text.len > SOURCES_REVIEWS_TOKEN_BYTES_MAX) return false;
    if (!core_buf_init(&enc_buf, work->token_enc, sizeof work->token_enc)) return false;
    if (url_pct_encode(&enc_buf, text) != URL_OK) return false;
    enc_len = core_buf_len(&enc_buf);
    if (enc_len == 0 || enc_len > SOURCES_REVIEWS_TOKEN_BYTES_MAX) return false;
    memcpy(&work->sum.token_bytes, &enc_len, sizeof work->sum.token_bytes);
    work->sum.has_next_token = 1;
    return true;
}

static bool parse_root_scalar(reviews_in_parse_work *work, const jpull_tok_t *key, jpull_kind_t kind) {
    if (reviews_in_key_is(key, "averageRating")) {
        if (kind != JP_NUMBER || work->reader.tok.overlong) return false;
        if (!reviews_in_parse_rating(work->reader.tok.text, &work->sum.average_milli)) return false;
        work->sum.has_rating = 1;
        return true;
    }
    if (reviews_in_key_is(key, "totalReviewCount")) {
        uint64_t count = 0;
        if (!reviews_in_read_u64(&work->reader, kind, UINT32_MAX, &count)) return false;
        memcpy(&work->sum.total_count, &count, sizeof work->sum.total_count);
        work->sum.has_total = 1;
        return true;
    }
    if (reviews_in_key_is(key, "nextPageToken")) return parse_next_token(work, kind);
    return reviews_in_skip_value(&work->reader, kind);
}

static bool handle_root_key(reviews_in_parse_work *work, const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = reviews_in_next_tok(&work->reader);
    if (reviews_in_key_is(key, "reviews")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->sum.has_reviews = 1;
        return parse_reviews_array(work, body);
    }
    if (reviews_in_key_is(key, "error")) {
        if (kind != JP_BEGIN_OBJ) return false;
        work->sum.has_error = 1;
        return parse_error_obj(work);
    }
    return parse_root_scalar(work, key, kind);
}

bool reviews_in_parse_envelope(reviews_in_parse_work *work, core_str_t body) {
    jpull_tok_t key;
    if (!reviews_in_reader_open(&work->reader, body)) return false;
    if (reviews_in_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_in_save_key(&work->reader, work->key_room, &key)) return false;
        if (!handle_root_key(work, &key, body)) return false;
    }
    return reviews_in_next_tok(&work->reader) == JP_END;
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
    work->cutoff.utc = poll->poll_base_set != 0 ? poll->poll_base_utc : (now_utc > window_s ? now_utc - window_s : 0);
    work->cutoff.nanos = poll->poll_base_set != 0 ? poll->poll_base_nanos : 0;
}

static void init_work(const reviews_in_poll *poll, const ev_head *head,
                      const outcall_answered *event, reviews_in_parse_work *work) {
    int64_t now_utc = head->time_us > 0 ? head->time_us / 1000000 : 0;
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
    if (work->in_blob != 0) memcpy(work->blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
    init_cutoff(poll, now_utc, work);
}

static bool matches_active_go(const reviews_in_poll *poll, const outcall_answered *event) {
    return poll->in_flight != 0 && poll->go_active != 0 && event->go_seq == poll->go_seq;
}

static void handle_list_answer(const reviews_in_poll *poll, core_str_t body,
                               reviews_in_parse_work *work, ev_out *out) {
    if (body.ptr == NULL || !reviews_in_parse_envelope(work, body)) work->sum.has_error = 1;
    memset(work->reader.text, 0, sizeof work->reader.text);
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
