#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static bool star_rating_of(core_str_t text, uint8_t *out_stars) {
    if (core_str_eq(text, core_str_from_cstr("STAR_RATING_UNSPECIFIED"))) *out_stars = 0;
    else if (core_str_eq(text, core_str_from_cstr("ONE"))) *out_stars = 1;
    else if (core_str_eq(text, core_str_from_cstr("TWO"))) *out_stars = 2;
    else if (core_str_eq(text, core_str_from_cstr("THREE"))) *out_stars = 3;
    else if (core_str_eq(text, core_str_from_cstr("FOUR"))) *out_stars = 4;
    else if (core_str_eq(text, core_str_from_cstr("FIVE"))) *out_stars = 5;
    else return false;
    return true;
}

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

static bool handle_id_or_name(reviews_in_reader *reader, const jpull_tok_t *key,
                              jpull_kind_t kind, reviews_in_item *item) {
    core_str_t text;
    if (!reviews_in_read_str(reader, kind, &text) || text.len == 0) return false;
    if (reviews_in_key_is(key, "reviewId")) {
        if (text.len > sizeof item->review_id) return false;
        memcpy(item->review_id, text.ptr, text.len);
        memcpy(&item->review_id_len, &text.len, sizeof item->review_id_len);
        if (!reviews_in_thread_hash(text, item->thread_key_hash)) return false;
        item->has_review_id = 1;
        return true;
    }
    if (!reviews_in_sender_hash(text, item->sender_hash)) return false;
    item->has_name = 1;
    return true;
}

static bool handle_time_field(reviews_in_reader *reader, const jpull_tok_t *key,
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
    if (!reviews_in_read_str(reader, kind, &text) || !star_rating_of(text, &item->stars)) return false;
    item->has_stars = 1;
    return true;
}

static bool handle_reply_field(reviews_in_reader *reader, jpull_kind_t kind, reviews_in_item *item) {
    if (kind == JP_NULL) return true;
    if (kind != JP_BEGIN_OBJ) return false;
    item->has_reply = 1;
    return reviews_in_skip_value(reader, kind);
}

static bool handle_item_key(reviews_in_reader *reader, const jpull_tok_t *key,
                            core_str_t body, reviews_in_item *item) {
    jpull_kind_t kind = reviews_in_next_tok(reader);
    if (reviews_in_key_is(key, "reviewId") || reviews_in_key_is(key, "name")) {
        return handle_id_or_name(reader, key, kind, item);
    }
    if (reviews_in_key_is(key, "createTime") || reviews_in_key_is(key, "updateTime")) {
        return handle_time_field(reader, key, kind, item);
    }
    if (reviews_in_key_is(key, "starRating")) return handle_star_field(reader, kind, item);
    if (reviews_in_key_is(key, "comment")) {
        if (kind == JP_NULL) return true;
        return kind == JP_STRING && capture_comment(reader, body, item);
    }
    if (reviews_in_key_is(key, "reviewReply")) return handle_reply_field(reader, kind, item);
    return reviews_in_skip_value(reader, kind);
}

static uint8_t finalize_item(reviews_in_item *item) {
    core_str_t review_id = {item->review_id, item->review_id_len};
    if (item->has_review_id == 0 || item->has_name == 0 || item->has_updated == 0 || item->has_stars == 0) {
        return REVIEWS_IN_ITEM_BAD;
    }
    if (!reviews_in_ext_hash(review_id, &item->updated, item->ext_id_hash)) return REVIEWS_IN_ITEM_BAD;
    if (item->has_created == 0) item->created = item->updated;
    if (item->has_comment == 0) {
        if (!reviews_in_text_hash((core_str_t){"", 0}, item->text_hash)) return REVIEWS_IN_ITEM_BAD;
        return REVIEWS_IN_ITEM_NO_TEXT;
    }
    return REVIEWS_IN_ITEM_OK;
}

uint8_t reviews_in_parse_item(reviews_in_reader *reader, core_str_t body, reviews_in_item *item) {
    char key_room[32];
    jpull_tok_t key;
    memset(item, 0, sizeof *item);
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_in_save_key(reader, key_room, &key)) return REVIEWS_IN_ITEM_BAD;
        if (!handle_item_key(reader, &key, body, item)) return REVIEWS_IN_ITEM_BAD;
    }
    return finalize_item(item);
}
