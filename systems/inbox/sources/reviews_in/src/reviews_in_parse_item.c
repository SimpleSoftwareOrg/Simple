#include <string.h>

#include "systems/inbox/sources/reviews_shared/reviews_shared.h"
#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static bool capture_comment(const reviews_in_reader *reader, core_str_t body, reviews_in_item *item) {
    uint64_t raw_off = reader->tok.offset;
    size_t text_len = reader->tok.text.len;
    if (reader->tok.overlong) return false;
    if (text_len == 0) return true;
    if (text_len > (size_t)SOURCES_TEXT_BYTES_MAX || raw_off > (uint64_t)SOURCES_TEXT_BYTES_MAX) return false;
    uint32_t raw_len = reviews_in_raw_str_len(body, raw_off);
    if (raw_len == 0 || !reviews_in_text_hash(reader->tok.text, item->text_hash)) return false;
    memcpy(&item->text_offset, &raw_off, sizeof item->text_offset);
    memcpy(&item->text_bytes, &text_len, sizeof item->text_bytes);
    item->text_raw_bytes = raw_len;
    item->has_comment = 1;
    return true;
}

static bool capture_review_id(reviews_in_item *item, core_str_t text) {
    if (text.len > sizeof item->review_id) return false;
    memcpy(item->review_id, text.ptr, text.len);
    memcpy(&item->review_id_len, &text.len, sizeof item->review_id_len);
    if (!reviews_in_thread_hash(text, item->thread_key_hash)) return false;
    item->has_review_id = 1;
    return true;
}

static bool capture_review_name(const reviews_in_parse_work *work, reviews_in_item *item,
                                core_str_t text) {
    char segment[REVIEWS_SHARED_SEGMENT_MAX];
    uint16_t segment_len = 0U;
    reviews_shared_target target = {{work->target_account, work->target_account_bytes},
                                    {work->target_location, work->target_location_bytes}};
    if (text.len > REVIEWS_IN_NAME_MAX_BYTES) return false;
    if (!reviews_in_sender_hash(text, item->sender_hash)) return false;
    item->has_name = 1;
    if (work->has_target != 0U && reviews_shared_name_id(target, text, segment, &segment_len)) {
        memcpy(item->name_id, segment, segment_len);
        item->name_id_len = segment_len;
        item->has_name_id = 1U;
    }
    return true;
}

static bool handle_id_or_name(const reviews_in_parse_work *work, const jpull_tok_t *key,
                              jpull_kind_t kind, reviews_in_item *item) {
    core_str_t text;
    if (!reviews_in_read_str(&work->reader, kind, &text) || text.len == 0) return false;
    if (reviews_in_key_is(key, "reviewId")) return capture_review_id(item, text);
    return capture_review_name(work, item, text);
}

static bool handle_time_field(const reviews_in_reader *reader, const jpull_tok_t *key,
                              jpull_kind_t kind, reviews_in_item *item) {
    core_str_t text;
    reviews_in_stamp stamp;
    if (!reviews_in_read_str(reader, kind, &text) || !reviews_in_parse_rfc3339(text, &stamp)) return false;
    if (reviews_in_key_is(key, "createTime")) {
        item->created = stamp;
        item->has_created = 1;
        return true;
    }
    item->updated = stamp;
    item->has_updated = 1;
    return true;
}

static bool handle_star_field(const reviews_in_reader *reader, jpull_kind_t kind, reviews_in_item *item) {
    core_str_t text;
    if (!reviews_in_read_str(reader, kind, &text)) return false;
    if (!reviews_shared_star_rating(text, &item->stars)) return false;
    item->has_stars = 1;
    return true;
}

static bool handle_reply_field(reviews_in_reader *reader, jpull_kind_t kind, reviews_in_item *item) {
    if (kind == JP_NULL) return true;
    if (kind != JP_BEGIN_OBJ) return false;
    item->has_reply = 1;
    return reviews_in_skip_value(reader, kind);
}

static bool handle_item_key(reviews_in_parse_work *work, const jpull_tok_t *key,
                            core_str_t body, reviews_in_item *item) {
    jpull_kind_t kind = reviews_in_next_tok(&work->reader);
    if (reviews_in_key_is(key, "reviewId") || reviews_in_key_is(key, "name")) {
        return handle_id_or_name(work, key, kind, item);
    }
    if (reviews_in_key_is(key, "createTime") || reviews_in_key_is(key, "updateTime")) {
        return handle_time_field(&work->reader, key, kind, item);
    }
    if (reviews_in_key_is(key, "starRating")) return handle_star_field(&work->reader, kind, item);
    if (reviews_in_key_is(key, "comment")) {
        if (kind == JP_NULL) return true;
        return kind == JP_STRING && capture_comment(&work->reader, body, item);
    }
    if (reviews_in_key_is(key, "reviewReply")) return handle_reply_field(&work->reader, kind, item);
    return reviews_in_skip_value(&work->reader, kind);
}

static void finalize_recipient(reviews_in_item *item) {
    core_str_t review_id = {item->review_id, item->review_id_len};
    if (item->has_name_id == 0U || item->has_review_id == 0U) return;
    if (item->review_id_len != item->name_id_len) return;
    if (memcmp(item->review_id, item->name_id, item->name_id_len) != 0) return;
    if (!reviews_shared_segment_ok(review_id.ptr, review_id.len)) return;
    if (!reviews_in_text_hash(review_id, item->recipient_hash)) return;
    memcpy(&item->recipient_bytes, &item->review_id_len, sizeof item->recipient_bytes);
    item->has_recipient = 1;
}

static uint8_t finalize_item(reviews_in_item *item) {
    core_str_t review_id = {item->review_id, item->review_id_len};
    if (item->has_review_id == 0 || item->has_name == 0 || item->has_updated == 0 || item->has_stars == 0) {
        return REVIEWS_IN_ITEM_BAD;
    }
    if (!reviews_in_ext_hash(review_id, &item->updated, item->ext_id_hash)) return REVIEWS_IN_ITEM_BAD;
    finalize_recipient(item);
    if (item->has_created == 0) item->created = item->updated;
    if (item->has_comment == 0) {
        if (!reviews_in_text_hash((core_str_t){"", 0}, item->text_hash)) return REVIEWS_IN_ITEM_BAD;
        return REVIEWS_IN_ITEM_NO_TEXT;
    }
    return REVIEWS_IN_ITEM_OK;
}

uint8_t reviews_in_parse_item(reviews_in_parse_work *work, core_str_t body, reviews_in_item *item) {
    char key_room[32];
    jpull_tok_t key;
    memset(item, 0, sizeof *item);
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_in_save_key(&work->reader, key_room, &key)) return REVIEWS_IN_ITEM_BAD;
        if (!handle_item_key(work, &key, body, item)) return REVIEWS_IN_ITEM_BAD;
    }
    return finalize_item(item);
}
