#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_ANSWER_REVIEWS_ANSWER_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_ANSWER_REVIEWS_ANSWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    REVIEWS_ANSWER_JSON_DEPTH = 16,
    REVIEWS_ANSWER_TEXT_SCRATCH = 16384,
    REVIEWS_ANSWER_PREIMAGE_BYTES = 384,
    REVIEWS_ANSWER_REVIEW_ID_MAX = 256,
    REVIEWS_ANSWER_NAME_MAX_BYTES = 360,
    REVIEWS_ANSWER_SEGMENT_MAX_BYTES = 128,
    REVIEWS_ANSWER_KEY_ROOM = 32
};

enum {
    REVIEWS_ANSWER_ITEM_OK = 0,
    REVIEWS_ANSWER_ITEM_NO_TEXT = 1,
    REVIEWS_ANSWER_ITEM_OLD = 2,
    REVIEWS_ANSWER_ITEM_BAD = 3
};

enum {
    REVIEWS_ANSWER_STEP_ERROR = 0,
    REVIEWS_ANSWER_STEP_ITEM = 1,
    REVIEWS_ANSWER_STEP_DONE = 2
};

typedef struct reviews_answer_stamp {
    int64_t utc;
    uint32_t nanos;
    uint32_t reserved;
} reviews_answer_stamp;

typedef struct reviews_answer_reader {
    jpull_t pull;
    jpull_tok_t tok;
    char text[REVIEWS_ANSWER_TEXT_SCRATCH];
} reviews_answer_reader;

typedef struct reviews_answer_item {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    uint8_t sender_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t recipient_hash[SOURCES_HASH_BYTES];
    char review_id[REVIEWS_ANSWER_REVIEW_ID_MAX];
    char name_id[REVIEWS_ANSWER_SEGMENT_MAX_BYTES];
    reviews_answer_stamp created;
    reviews_answer_stamp updated;
    uint32_t text_offset;
    uint32_t text_raw_bytes;
    uint32_t text_bytes;
    uint16_t review_id_len;
    uint16_t name_id_len;
    uint16_t recipient_bytes;
    uint8_t stars;
    uint8_t has_reply;
    uint8_t has_review_id;
    uint8_t has_name;
    uint8_t has_name_id;
    uint8_t has_recipient;
    uint8_t has_created;
    uint8_t has_updated;
    uint8_t has_stars;
    uint8_t has_comment;
} reviews_answer_item;

typedef struct reviews_answer_sum {
    reviews_answer_stamp newest;
    uint32_t error_code;
    uint32_t total_count;
    uint16_t token_bytes;
    uint16_t average_milli;
    uint16_t reviews;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint8_t has_newest;
    uint8_t has_rating;
    uint8_t has_total;
    uint8_t has_next_token;
    uint8_t hit_cutoff;
    uint8_t has_reviews;
    uint8_t has_error;
    uint8_t reserved;
} reviews_answer_sum;

typedef void (*reviews_answer_sink)(void *context, const reviews_answer_item *item);

typedef struct reviews_answer_sink_ops {
    reviews_answer_sink sink;
} reviews_answer_sink_ops;

typedef struct reviews_answer_work {
    reviews_answer_reader reader;
    reviews_answer_item item;
    reviews_answer_sum sum;
    reviews_answer_stamp cutoff;
    const reviews_answer_sink_ops *sink;
    void *sink_context;
    char token_enc[SOURCES_REVIEWS_TOKEN_BYTES_MAX + 1];
    char key_room[REVIEWS_ANSWER_KEY_ROOM];
    jpull_tok_t key_tok;
    uint32_t seen_item_keys;
    char target_account[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    char target_location[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t target_account_bytes;
    uint8_t target_location_bytes;
    uint8_t has_target;
    uint8_t phase;
} reviews_answer_work;

__attribute__((warn_unused_result)) uint16_t reviews_answer_sat_add(uint16_t left, uint16_t right);

__attribute__((warn_unused_result)) bool reviews_answer_thread_hash(core_str_t review_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool reviews_answer_sender_hash(core_str_t review_name, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool reviews_answer_ext_hash(core_str_t review_id, const reviews_answer_stamp *updated,
                                                                 uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool reviews_answer_text_hash(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]);

__attribute__((warn_unused_result)) bool reviews_answer_parse_rfc3339(core_str_t text, reviews_answer_stamp *out_stamp);
__attribute__((warn_unused_result)) bool reviews_answer_parse_rating(core_str_t text, uint16_t *out_milli);
__attribute__((warn_unused_result)) int32_t reviews_answer_stamp_cmp(const reviews_answer_stamp *left, const reviews_answer_stamp *right);

__attribute__((warn_unused_result)) bool reviews_answer_reader_open(reviews_answer_reader *reader, core_str_t body);
__attribute__((warn_unused_result)) jpull_kind_t reviews_answer_next_tok(reviews_answer_reader *reader);
__attribute__((warn_unused_result)) bool reviews_answer_skip_value(reviews_answer_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) bool reviews_answer_read_u64(const reviews_answer_reader *reader, jpull_kind_t kind, uint64_t most,
                                                                 uint64_t *out_value);
__attribute__((warn_unused_result)) bool reviews_answer_read_str(const reviews_answer_reader *reader, jpull_kind_t kind, core_str_t *out_text);
__attribute__((warn_unused_result)) bool reviews_answer_save_key(const reviews_answer_reader *reader, char room[REVIEWS_ANSWER_KEY_ROOM], jpull_tok_t *out_key);
__attribute__((warn_unused_result)) bool reviews_answer_key_is(const jpull_tok_t *tok, const char *name);
__attribute__((warn_unused_result)) uint32_t reviews_answer_raw_str_len(core_str_t body, uint64_t start_offset);

__attribute__((warn_unused_result)) uint8_t reviews_answer_parse_item(reviews_answer_work *work, core_str_t body, reviews_answer_item *item);
__attribute__((warn_unused_result)) bool reviews_answer_parse_reviews_array(reviews_answer_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool reviews_answer_parse_error_obj(reviews_answer_work *work);
__attribute__((warn_unused_result)) bool reviews_answer_parse_root_scalar(reviews_answer_work *work, const jpull_tok_t *key, jpull_kind_t kind);
__attribute__((warn_unused_result)) bool reviews_answer_parse_handle_root_key(reviews_answer_work *work, const jpull_tok_t *key, core_str_t body);
__attribute__((warn_unused_result)) bool reviews_answer_parse_envelope(reviews_answer_work *work, core_str_t body, const reviews_answer_sink_ops *sink,
                                                                       void *context);
__attribute__((warn_unused_result)) bool reviews_answer_parse_begin(reviews_answer_work *work, core_str_t body);
__attribute__((warn_unused_result)) uint8_t reviews_answer_parse_step(reviews_answer_work *work, core_str_t body);

#endif
