#include <string.h>

#include "lib/fmt/pct/pct.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

uint16_t reviews_answer_sat_add(uint16_t left, uint16_t right) {
    uint32_t sum = (uint32_t)left + (uint32_t)right;
    uint16_t out = 0;
    if (sum > UINT16_MAX) return UINT16_MAX;
    memcpy(&out, &sum, sizeof out);
    return out;
}

static void reviews_answer_record_newest(reviews_answer_sum *sum, const reviews_answer_stamp *stamp) {
    if (sum->has_newest == 0 || reviews_answer_stamp_cmp(stamp, &sum->newest) > 0) {
        sum->newest = *stamp;
        sum->has_newest = 1;
    }
}

static void reviews_answer_stage_item(reviews_answer_work *work, uint8_t item_code) {
    uint16_t slot = work->sum.accepted;
    if (slot >= SOURCES_REVIEWS_PAGE_SIZE) {
        work->sum.dropped = reviews_answer_sat_add(work->sum.dropped, 1);
        return;
    }
    if (item_code == REVIEWS_ANSWER_ITEM_NO_TEXT) {
        work->sum.no_text = reviews_answer_sat_add(work->sum.no_text, 1);
    }
    if (work->sink != NULL) work->sink(work->sink_context, &work->item);
    work->sum.accepted = reviews_answer_sat_add(slot, 1);
}

bool reviews_answer_parse_reviews_array(reviews_answer_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ || work->sum.reviews >= SOURCES_REVIEWS_PAGE_SIZE) return false;
        uint8_t item_code = reviews_answer_parse_item(work, body, &work->item);
        if (item_code == REVIEWS_ANSWER_ITEM_BAD) return false;
        work->sum.reviews = reviews_answer_sat_add(work->sum.reviews, 1);
        if (work->sum.hit_cutoff != 0 ||
            reviews_answer_stamp_cmp(&work->item.updated, &work->cutoff) <= 0) {
            work->sum.hit_cutoff = 1;
            work->sum.dropped = reviews_answer_sat_add(work->sum.dropped, 1);
            continue;
        }
        reviews_answer_record_newest(&work->sum, &work->item.updated);
        reviews_answer_stage_item(work, item_code);
    }
}

bool reviews_answer_parse_error_obj(reviews_answer_work *work) {
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        bool is_code = reviews_answer_key_is(&work->reader.tok, "code");
        kind = reviews_answer_next_tok(&work->reader);
        if (is_code) {
            uint64_t code = 0;
            if (!reviews_answer_read_u64(&work->reader, kind, OUTCALL_STATUS_MAX, &code)) return false;
            memcpy(&work->sum.error_code, &code, sizeof work->sum.error_code);
        } else if (!reviews_answer_skip_value(&work->reader, kind)) {
            return false;
        }
    }
}

static bool reviews_answer_parse_next_token(reviews_answer_work *work, jpull_kind_t kind) {
    core_str_t text;
    core_buf_t enc_buf;
    size_t enc_len;
    if (!reviews_answer_read_str(&work->reader, kind, &text)) return false;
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

bool reviews_answer_parse_root_scalar(reviews_answer_work *work, const jpull_tok_t *key, jpull_kind_t kind) {
    if (reviews_answer_key_is(key, "averageRating")) {
        if (kind != JP_NUMBER || work->reader.tok.overlong) return false;
        if (!reviews_answer_parse_rating(work->reader.tok.text, &work->sum.average_milli)) return false;
        work->sum.has_rating = 1;
        return true;
    }
    if (reviews_answer_key_is(key, "totalReviewCount")) {
        uint64_t count = 0;
        if (!reviews_answer_read_u64(&work->reader, kind, UINT32_MAX, &count)) return false;
        memcpy(&work->sum.total_count, &count, sizeof work->sum.total_count);
        work->sum.has_total = 1;
        return true;
    }
    if (reviews_answer_key_is(key, "nextPageToken")) return reviews_answer_parse_next_token(work, kind);
    return reviews_answer_skip_value(&work->reader, kind);
}
