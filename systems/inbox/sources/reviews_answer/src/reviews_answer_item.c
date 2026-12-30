#include <string.h>

#include "systems/inbox/sources/reviews_answer/reviews_answer.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

enum {
    REVIEWS_ANSWER_ITEM_KEY_REVIEW_ID = 1,
    REVIEWS_ANSWER_ITEM_KEY_NAME = 2,
    REVIEWS_ANSWER_ITEM_KEY_CREATE_TIME = 4,
    REVIEWS_ANSWER_ITEM_KEY_UPDATE_TIME = 8,
    REVIEWS_ANSWER_ITEM_KEY_STAR_RATING = 16,
    REVIEWS_ANSWER_ITEM_KEY_COMMENT = 32,
    REVIEWS_ANSWER_ITEM_KEY_REVIEW_REPLY = 64
};

static bool reviews_answer_capture_comment(const reviews_answer_reader *reader, core_str_t body,
                                           reviews_answer_item *item) {
    uint64_t raw_off = reader->tok.offset;
    size_t text_len = reader->tok.text.len;
    if (reader->tok.overlong) return false;
    if (text_len == 0) return true;
    if (text_len > (size_t)SOURCES_TEXT_BYTES_MAX || raw_off > (uint64_t)SOURCES_TEXT_BYTES_MAX) return false;
    uint32_t raw_len = reviews_answer_raw_str_len(body, raw_off);
    if (raw_len == 0 || !reviews_answer_text_hash(reader->tok.text, item->text_hash)) return false;
    memcpy(&item->text_offset, &raw_off, sizeof item->text_offset);
    memcpy(&item->text_bytes, &text_len, sizeof item->text_bytes);
    item->text_raw_bytes = raw_len;
    item->has_comment = 1;
    return true;
}

static bool reviews_answer_capture_review_id(reviews_answer_item *item, core_str_t text) {
    if (text.len > sizeof item->review_id) return false;
    memcpy(item->review_id, text.ptr, text.len);
    memcpy(&item->review_id_len, &text.len, sizeof item->review_id_len);
    if (!reviews_answer_thread_hash(text, item->thread_key_hash)) return false;
    item->has_review_id = 1;
    return true;
}

static bool reviews_answer_capture_review_name(const reviews_answer_work *work, reviews_answer_item *item,
                                               core_str_t text) {
    char segment[REVIEWS_SHARED_SEGMENT_MAX];
    uint16_t segment_len = 0U;
    reviews_shared_target target = {{work->target_account, work->target_account_bytes},
                                    {work->target_location, work->target_location_bytes}};
    if (text.len > REVIEWS_ANSWER_NAME_MAX_BYTES) return false;
    if (!reviews_answer_sender_hash(text, item->sender_hash)) return false;
    item->has_name = 1;
    if (work->has_target != 0U && reviews_shared_name_id(target, text, segment, &segment_len)) {
        memcpy(item->name_id, segment, segment_len);
        item->name_id_len = segment_len;
        item->has_name_id = 1U;
    }
    return true;
}

static bool reviews_answer_handle_id_or_name(const reviews_answer_work *work, const jpull_tok_t *key,
                                             jpull_kind_t kind, reviews_answer_item *item) {
    core_str_t text;
    if (!reviews_answer_read_str(&work->reader, kind, &text) || text.len == 0) return false;
    if (reviews_answer_key_is(key, "reviewId")) return reviews_answer_capture_review_id(item, text);
    return reviews_answer_capture_review_name(work, item, text);
}

static bool reviews_answer_handle_time_field(const reviews_answer_reader *reader, const jpull_tok_t *key,
                                             jpull_kind_t kind, reviews_answer_item *item) {
    core_str_t text;
    reviews_answer_stamp stamp;
    if (!reviews_answer_read_str(reader, kind, &text)) return false;
    if (!reviews_answer_parse_rfc3339(text, &stamp)) return false;
    if (reviews_answer_key_is(key, "createTime")) {
        item->created = stamp;
        item->has_created = 1;
        return true;
    }
    item->updated = stamp;
    item->has_updated = 1;
    return true;
}

static bool reviews_answer_handle_star_field(const reviews_answer_reader *reader, jpull_kind_t kind,
                                             reviews_answer_item *item) {
    core_str_t text;
    if (!reviews_answer_read_str(reader, kind, &text)) return false;
    if (!reviews_shared_star_rating(text, &item->stars)) return false;
    item->has_stars = 1;
    return true;
}

static bool reviews_answer_handle_reply_field(reviews_answer_reader *reader, jpull_kind_t kind,
                                              reviews_answer_item *item) {
    if (kind == JP_NULL) return true;
    if (kind != JP_BEGIN_OBJ) return false;
    item->has_reply = 1;
    return reviews_answer_skip_value(reader, kind);
}

static uint32_t reviews_answer_item_key_bit(const jpull_tok_t *key) {
    if (reviews_answer_key_is(key, "reviewId")) return REVIEWS_ANSWER_ITEM_KEY_REVIEW_ID;
    if (reviews_answer_key_is(key, "name")) return REVIEWS_ANSWER_ITEM_KEY_NAME;
    if (reviews_answer_key_is(key, "createTime")) return REVIEWS_ANSWER_ITEM_KEY_CREATE_TIME;
    if (reviews_answer_key_is(key, "updateTime")) return REVIEWS_ANSWER_ITEM_KEY_UPDATE_TIME;
    if (reviews_answer_key_is(key, "starRating")) return REVIEWS_ANSWER_ITEM_KEY_STAR_RATING;
    if (reviews_answer_key_is(key, "comment")) return REVIEWS_ANSWER_ITEM_KEY_COMMENT;
    if (reviews_answer_key_is(key, "reviewReply")) return REVIEWS_ANSWER_ITEM_KEY_REVIEW_REPLY;
    return 0U;
}

static bool reviews_answer_mark_item_key(reviews_answer_work *work, const jpull_tok_t *key) {
    uint32_t bit = reviews_answer_item_key_bit(key);
    if (bit == 0U) return true;
    if ((work->seen_item_keys & bit) != 0U) return false;
    work->seen_item_keys |= bit;
    return true;
}

static bool reviews_answer_handle_item_key(reviews_answer_work *work, const jpull_tok_t *key,
                                           core_str_t body, reviews_answer_item *item) {
    jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
    if (reviews_answer_key_is(key, "reviewId") || reviews_answer_key_is(key, "name")) {
        return reviews_answer_handle_id_or_name(work, key, kind, item);
    }
    if (reviews_answer_key_is(key, "createTime") || reviews_answer_key_is(key, "updateTime")) {
        return reviews_answer_handle_time_field(&work->reader, key, kind, item);
    }
    if (reviews_answer_key_is(key, "starRating")) return reviews_answer_handle_star_field(&work->reader, kind, item);
    if (reviews_answer_key_is(key, "comment")) {
        if (kind == JP_NULL) return true;
        return kind == JP_STRING && reviews_answer_capture_comment(&work->reader, body, item);
    }
    if (reviews_answer_key_is(key, "reviewReply")) return reviews_answer_handle_reply_field(&work->reader, kind, item);
    return reviews_answer_skip_value(&work->reader, kind);
}

static void reviews_answer_finalize_recipient(reviews_answer_item *item) {
    core_str_t review_id = {item->review_id, item->review_id_len};
    if (item->has_name_id == 0U || item->has_review_id == 0U) return;
    if (item->review_id_len != item->name_id_len) return;
    if (memcmp(item->review_id, item->name_id, item->name_id_len) != 0) return;
    if (!reviews_shared_segment_ok(review_id.ptr, review_id.len)) return;
    if (!reviews_answer_text_hash(review_id, item->recipient_hash)) return;
    memcpy(&item->recipient_bytes, &item->review_id_len, sizeof item->recipient_bytes);
    item->has_recipient = 1;
}

static uint8_t reviews_answer_finalize_item(reviews_answer_item *item) {
    core_str_t review_id = {item->review_id, item->review_id_len};
    if (item->has_review_id == 0 || item->has_name == 0 || item->has_updated == 0 || item->has_stars == 0) {
        return REVIEWS_ANSWER_ITEM_BAD;
    }
    if (!reviews_answer_ext_hash(review_id, &item->updated, item->ext_id_hash)) return REVIEWS_ANSWER_ITEM_BAD;
    reviews_answer_finalize_recipient(item);
    if (item->has_created == 0) item->created = item->updated;
    if (item->has_comment == 0) {
        if (!reviews_answer_text_hash((core_str_t){"", 0}, item->text_hash)) return REVIEWS_ANSWER_ITEM_BAD;
        return REVIEWS_ANSWER_ITEM_NO_TEXT;
    }
    return REVIEWS_ANSWER_ITEM_OK;
}

uint8_t reviews_answer_parse_item(reviews_answer_work *work, core_str_t body, reviews_answer_item *item) {
    char key_room[REVIEWS_ANSWER_KEY_ROOM];
    jpull_tok_t key;
    memset(item, 0, sizeof *item);
    work->seen_item_keys = 0U;
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_answer_save_key(&work->reader, key_room, &key)) {
            return REVIEWS_ANSWER_ITEM_BAD;
        }
        if (!reviews_answer_mark_item_key(work, &key)) return REVIEWS_ANSWER_ITEM_BAD;
        if (!reviews_answer_handle_item_key(work, &key, body, item)) return REVIEWS_ANSWER_ITEM_BAD;
    }
    return reviews_answer_finalize_item(item);
}
