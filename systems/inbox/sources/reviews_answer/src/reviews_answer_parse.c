#include <string.h>

#include "lib/fmt/pct/pct.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

enum {
    REVIEWS_ANSWER_PHASE_START = 0,
    REVIEWS_ANSWER_PHASE_ROOT = 1,
    REVIEWS_ANSWER_PHASE_ARRAY = 2,
    REVIEWS_ANSWER_PHASE_DONE = 3,
    REVIEWS_ANSWER_PHASE_ERROR = 4
};

enum {
    REVIEWS_ANSWER_STEP_AGAIN = 3
};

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
    if (work->sink != NULL && work->sink->sink != NULL) work->sink->sink(work->sink_context, &work->item);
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

static bool reviews_answer_read_error_code(reviews_answer_work *work, jpull_kind_t kind) {
    uint64_t code = 0;
    if (!reviews_answer_read_u64(&work->reader, kind, OUTCALL_STATUS_MAX, &code)) return false;
    memcpy(&work->sum.error_code, &code, sizeof work->sum.error_code);
    return true;
}

bool reviews_answer_parse_error_obj(reviews_answer_work *work) {
    uint8_t has_code = 0U;
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return has_code != 0U;
        if (kind != JP_KEY) return false;
        if (reviews_answer_key_is(&work->reader.tok, "code")) {
            if (has_code != 0U) return false;
            has_code = 1U;
            kind = reviews_answer_next_tok(&work->reader);
            if (!reviews_answer_read_error_code(work, kind)) return false;
        } else {
            kind = reviews_answer_next_tok(&work->reader);
            if (!reviews_answer_skip_value(&work->reader, kind)) return false;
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

static uint8_t reviews_answer_step_fail(reviews_answer_work *work) {
    work->phase = REVIEWS_ANSWER_PHASE_ERROR;
    return REVIEWS_ANSWER_STEP_ERROR;
}

static bool reviews_answer_item_dropped(reviews_answer_work *work) {
    if (work->sum.hit_cutoff != 0 ||
        reviews_answer_stamp_cmp(&work->item.updated, &work->cutoff) <= 0) {
        work->sum.hit_cutoff = 1;
        work->sum.dropped = reviews_answer_sat_add(work->sum.dropped, 1);
        return true;
    }
    return false;
}

static bool reviews_answer_stage_parse(reviews_answer_work *work, uint8_t item_code) {
    uint16_t slot = work->sum.accepted;
    if (slot >= SOURCES_REVIEWS_PAGE_SIZE) {
        work->sum.dropped = reviews_answer_sat_add(work->sum.dropped, 1);
        return false;
    }
    if (item_code == REVIEWS_ANSWER_ITEM_NO_TEXT) {
        work->sum.no_text = reviews_answer_sat_add(work->sum.no_text, 1);
    }
    work->sum.accepted = reviews_answer_sat_add(slot, 1);
    return true;
}

static uint8_t reviews_answer_parse_array_step(reviews_answer_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_ARR) return REVIEWS_ANSWER_STEP_AGAIN;
        if (kind != JP_BEGIN_OBJ || work->sum.reviews >= SOURCES_REVIEWS_PAGE_SIZE) {
            return REVIEWS_ANSWER_STEP_ERROR;
        }
        uint8_t item_code = reviews_answer_parse_item(work, body, &work->item);
        if (item_code == REVIEWS_ANSWER_ITEM_BAD) return REVIEWS_ANSWER_STEP_ERROR;
        work->sum.reviews = reviews_answer_sat_add(work->sum.reviews, 1);
        if (reviews_answer_item_dropped(work)) continue;
        reviews_answer_record_newest(&work->sum, &work->item.updated);
        if (reviews_answer_stage_parse(work, item_code)) return REVIEWS_ANSWER_STEP_ITEM;
    }
}

static uint8_t reviews_answer_parse_root_entry(reviews_answer_work *work) {
    jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
    if (reviews_answer_key_is(&work->key_tok, "reviews")) {
        if (kind != JP_BEGIN_ARR) return REVIEWS_ANSWER_STEP_ERROR;
        work->sum.has_reviews = 1;
        work->phase = REVIEWS_ANSWER_PHASE_ARRAY;
        return REVIEWS_ANSWER_STEP_AGAIN;
    }
    if (reviews_answer_key_is(&work->key_tok, "error")) {
        if (kind != JP_BEGIN_OBJ) return REVIEWS_ANSWER_STEP_ERROR;
        work->sum.has_error = 1;
        return reviews_answer_parse_error_obj(work) ? REVIEWS_ANSWER_STEP_AGAIN : REVIEWS_ANSWER_STEP_ERROR;
    }
    if (!reviews_answer_parse_root_scalar(work, &work->key_tok, kind)) return REVIEWS_ANSWER_STEP_ERROR;
    return REVIEWS_ANSWER_STEP_AGAIN;
}

static uint8_t reviews_answer_parse_root_step(reviews_answer_work *work) {
    jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
    if (kind == JP_END_OBJ) {
        if (reviews_answer_next_tok(&work->reader) != JP_END) return REVIEWS_ANSWER_STEP_ERROR;
        work->phase = REVIEWS_ANSWER_PHASE_DONE;
        return REVIEWS_ANSWER_STEP_DONE;
    }
    if (kind != JP_KEY || !reviews_answer_save_key(&work->reader, work->key_room, &work->key_tok)) {
        return REVIEWS_ANSWER_STEP_ERROR;
    }
    return reviews_answer_parse_root_entry(work);
}

static uint8_t reviews_answer_parse_phase_step(reviews_answer_work *work, core_str_t body) {
    if (work->phase != REVIEWS_ANSWER_PHASE_ARRAY) return reviews_answer_parse_root_step(work);
    uint8_t step = reviews_answer_parse_array_step(work, body);
    if (step == REVIEWS_ANSWER_STEP_AGAIN) work->phase = REVIEWS_ANSWER_PHASE_ROOT;
    return step;
}

bool reviews_answer_parse_begin(reviews_answer_work *work, core_str_t body) {
    work->phase = REVIEWS_ANSWER_PHASE_START;
    if (!reviews_answer_reader_open(&work->reader, body)) {
        work->phase = REVIEWS_ANSWER_PHASE_ERROR;
        return false;
    }
    if (reviews_answer_next_tok(&work->reader) != JP_BEGIN_OBJ) {
        work->phase = REVIEWS_ANSWER_PHASE_ERROR;
        return false;
    }
    work->phase = REVIEWS_ANSWER_PHASE_ROOT;
    return true;
}

uint8_t reviews_answer_parse_step(reviews_answer_work *work, core_str_t body) {
    uint8_t step = REVIEWS_ANSWER_STEP_AGAIN;
    if (work->phase != REVIEWS_ANSWER_PHASE_ROOT && work->phase != REVIEWS_ANSWER_PHASE_ARRAY) {
        if (work->phase == REVIEWS_ANSWER_PHASE_DONE) return REVIEWS_ANSWER_STEP_DONE;
        if (work->phase == REVIEWS_ANSWER_PHASE_ERROR) return REVIEWS_ANSWER_STEP_ERROR;
        return reviews_answer_step_fail(work);
    }
    while (step == REVIEWS_ANSWER_STEP_AGAIN) step = reviews_answer_parse_phase_step(work, body);
    if (step == REVIEWS_ANSWER_STEP_ERROR) work->phase = REVIEWS_ANSWER_PHASE_ERROR;
    return step;
}
