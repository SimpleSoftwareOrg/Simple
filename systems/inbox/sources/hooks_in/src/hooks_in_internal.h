#ifndef SYSTEMS_INBOX_SOURCES_HOOKS_IN_SRC_HOOKS_IN_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_HOOKS_IN_SRC_HOOKS_IN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"

enum {
    HOOKS_IN_KEY_MAX_BYTES = 32,
    HOOKS_IN_PREIMAGE_BYTES = 256
};

enum {
    HOOKS_IN_VERB_ADD = 0,
    HOOKS_IN_VERB_EDITED = 1,
    HOOKS_IN_VERB_REMOVE = 2
};

enum {
    HOOKS_IN_ITEM_OK = 0,
    HOOKS_IN_ITEM_NO_TEXT = 1,
    HOOKS_IN_ITEM_ECHO = 2,
    HOOKS_IN_ITEM_OWN_SENDER = 3,
    HOOKS_IN_ITEM_REMOVED = 4,
    HOOKS_IN_ITEM_BAD = 5
};

typedef struct hooks_in_reader {
    jpull_t pull;
    jpull_tok_t tok;
    char text[HOOKS_IN_TEXT_SCRATCH];
    uint32_t tokens;
    uint32_t reserved;
} hooks_in_reader;

typedef struct hooks_in_dm_fields {
    char sender_id[HOOKS_IN_ID_MAX_BYTES];
    char mid[HOOKS_IN_ID_MAX_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    int64_t timestamp_ms;
    uint32_t sender_len;
    uint32_t mid_len;
    uint32_t text_offset;
    uint32_t text_len;
    uint8_t has_sender;
    uint8_t has_recipient;
    uint8_t has_time;
    uint8_t has_mid;
    uint8_t has_text;
    uint8_t is_echo;
    uint8_t reserved[2];
} hooks_in_dm_fields;

typedef struct hooks_in_comment_fields {
    char comment_id[HOOKS_IN_ID_MAX_BYTES];
    char from_id[HOOKS_IN_ID_MAX_BYTES];
    char parent_id[HOOKS_IN_ID_MAX_BYTES];
    char post_id[HOOKS_IN_ID_MAX_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    int64_t created_utc;
    uint32_t comment_len;
    uint32_t from_len;
    uint32_t parent_len;
    uint32_t post_len;
    uint32_t text_offset;
    uint32_t text_len;
    uint8_t has_comment_id;
    uint8_t has_from;
    uint8_t has_parent;
    uint8_t has_post;
    uint8_t has_time;
    uint8_t has_text;
    uint8_t used_text_key;
    uint8_t verb;
} hooks_in_comment_fields;

typedef struct hooks_in_entry_info {
    uint8_t account_hash[SOURCES_HASH_BYTES];
    sources_hook_ended saved_ended;
    int64_t entry_utc;
    uint16_t saved_accepted;
    uint16_t saved_items;
    uint8_t has_id;
    uint8_t has_time;
    uint8_t has_messaging;
    uint8_t has_changes;
} hooks_in_entry_info;

typedef struct hooks_in_parse_work {
    hooks_in_reader reader;
    hooks_in_dm_fields dm_item;
    hooks_in_comment_fields cmt_item;
    hooks_in_entry_info entry;
    sources_message_ready ready[SOURCES_HOOK_ITEMS_MAX];
    sources_text_span span[SOURCES_HOOK_ITEMS_MAX];
    sources_hook_seen seen[SOURCES_HOOK_ITEMS_MAX];
    sources_recipient_blob recipient[SOURCES_HOOK_ITEMS_MAX];
    uint8_t has_recipient[SOURCES_HOOK_ITEMS_MAX];
    sources_hook_ended ended;
    char edit_ids[SOURCES_HOOK_ITEMS_MAX][HOOKS_IN_ID_MAX_BYTES];
    uint16_t edit_id_lens[SOURCES_HOOK_ITEMS_MAX];
    uint8_t need_entry_time[SOURCES_HOOK_ITEMS_MAX];
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    uint8_t tmp_sender_hash[SOURCES_HASH_BYTES];
    uint8_t tmp_ext_hash[SOURCES_HASH_BYTES];
    uint8_t tmp_text_hash[SOURCES_HASH_BYTES];
    uint8_t tmp_thread_hash[SOURCES_HASH_BYTES];
    char tmp_key_outer[HOOKS_IN_KEY_MAX_BYTES];
    char tmp_key_inner[HOOKS_IN_KEY_MAX_BYTES];
    jpull_tok_t tmp_tok_outer;
    jpull_tok_t tmp_tok_inner;
    int64_t arrived_utc;
    uint32_t dm_window_s;
    uint32_t comment_window_s;
    uint16_t items_seen;
    uint8_t product;
    uint8_t has_object;
    uint8_t has_entry;
    uint8_t bad_shape;
    uint8_t reserved[2];
} hooks_in_parse_work;

_Static_assert(sizeof(hooks_in_parse_work) <= HOOKS_IN_SCRATCH_BYTES, "parse work fits scratch");

__attribute__((warn_unused_result)) bool hooks_in_valid_product(uint8_t product);
__attribute__((warn_unused_result)) bool hooks_in_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint16_t hooks_in_sat_inc16(uint16_t value);
__attribute__((warn_unused_result)) uint32_t hooks_in_sat_add32(uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) int64_t hooks_in_add_window(int64_t base_utc, uint32_t window_s);
__attribute__((warn_unused_result)) int64_t hooks_in_normalize_utc(int64_t raw_time);
__attribute__((warn_unused_result)) uint8_t hooks_in_channel_for(uint8_t product, bool is_comment);
__attribute__((warn_unused_result)) bool hooks_in_size_to_u32(size_t value, uint32_t limit, uint32_t *out_value);
__attribute__((warn_unused_result)) bool hooks_in_size_to_u16(size_t value, uint16_t limit, uint16_t *out_value);

typedef struct hooks_in_edit_ref {
    core_str_t comment_id;
    int64_t item_utc;
    uint8_t product;
    uint8_t reserved[7];
} hooks_in_edit_ref;

__attribute__((warn_unused_result)) bool hooks_in_text_hash(const unsigned char *bytes, size_t length, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_segment_ok(const char *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool hooks_in_dm_ext_hash(uint8_t product, core_str_t mid, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_thread_hash(uint8_t product, core_str_t thread_ref, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_comment_add_hash(uint8_t product, core_str_t comment_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_comment_edit_hash(const hooks_in_edit_ref *ref, const uint8_t text_hash[SOURCES_HASH_BYTES],
                                                                    uint8_t out_hash[SOURCES_HASH_BYTES]);

__attribute__((warn_unused_result)) bool hooks_in_reader_open(hooks_in_reader *reader, core_str_t body);
__attribute__((warn_unused_result)) jpull_kind_t hooks_in_next_tok(hooks_in_reader *reader);
__attribute__((warn_unused_result)) bool hooks_in_skip_value(hooks_in_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) bool hooks_in_key_is(const jpull_tok_t *tok, const char *name);
__attribute__((warn_unused_result)) bool hooks_in_save_key(const hooks_in_reader *reader, char room[HOOKS_IN_KEY_MAX_BYTES], jpull_tok_t *out_key);
__attribute__((warn_unused_result)) bool hooks_in_read_str(const hooks_in_reader *reader, jpull_kind_t kind, core_str_t *out_text);
__attribute__((warn_unused_result)) bool hooks_in_read_id(const hooks_in_reader *reader, jpull_kind_t kind, char room[HOOKS_IN_ID_MAX_BYTES],
                                                          uint32_t *out_len);
__attribute__((warn_unused_result)) bool hooks_in_read_u63(const hooks_in_reader *reader, jpull_kind_t kind, int64_t *out_value);
__attribute__((warn_unused_result)) bool hooks_in_raw_content_span(core_str_t body, uint64_t quote_offset, uint32_t *out_offset, uint32_t *out_len);

__attribute__((warn_unused_result)) bool hooks_in_parse_dm_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_parse_change_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_stage_item(const hooks_in_book *book, hooks_in_parse_work *work, const hooks_in_entry_info *info,
                                                             uint8_t status);
__attribute__((warn_unused_result)) bool hooks_in_finalize_entry(const hooks_in_book *book, hooks_in_parse_work *work);
__attribute__((warn_unused_result)) bool hooks_in_handle_entry_key(const hooks_in_book *book, hooks_in_parse_work *work,
                                                                   const jpull_tok_t *key, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_parse_entry_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_parse_entry_array(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_parse_body(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool hooks_in_seen_in_work(const hooks_in_parse_work *work, const uint8_t ext_id_hash[SOURCES_HASH_BYTES]);

void hooks_in_on_received(const ev_view *view, const ev_head *head,
                          const hooks_received *event, ev_out *out);

void hooks_in_book_on_settings(void *state, const ev_head *head, const sources_hook_settings *event,
                               ev_bytes tail);
void hooks_in_book_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event);
void hooks_in_book_on_seen(void *state, const ev_head *head, const sources_hook_seen *event);
void hooks_in_book_on_ended(void *state, const ev_head *head, const sources_hook_ended *event);

__attribute__((warn_unused_result)) const hooks_in_book *hooks_in_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool hooks_in_emit_message_ready(ev_out *out, const sources_message_ready *event);
__attribute__((warn_unused_result)) bool hooks_in_emit_message_window(ev_out *out, const sources_message_window *event);
__attribute__((warn_unused_result)) bool hooks_in_emit_text_span(ev_out *out, const sources_text_span *event);
__attribute__((warn_unused_result)) bool hooks_in_emit_seen(ev_out *out, const sources_hook_seen *event);
__attribute__((warn_unused_result)) bool hooks_in_emit_recipient_blob_long(ev_out *out, const sources_recipient_blob *event);
__attribute__((warn_unused_result)) bool hooks_in_emit_ended(ev_out *out, const sources_hook_ended *event);

#endif
