#ifndef LIB_FMT_PAGETREE_SRC_PAGETREE_INTERNAL_H
#define LIB_FMT_PAGETREE_SRC_PAGETREE_INTERNAL_H

#include "lib/fmt/pagetree/pagetree.h"

typedef struct pagetree_json_cursor {
    jpull_t *pull;
    jpull_tok_t token;
    pagetree_code error;
} pagetree_json_cursor;

__attribute__((warn_unused_result)) pagetree_code pagetree_map_jpull_err(jpull_err_t err);
__attribute__((warn_unused_result)) jpull_kind_t pagetree_next_token(pagetree_json_cursor *cursor);
__attribute__((warn_unused_result)) bool pagetree_read_u32(pagetree_json_cursor *cursor, uint32_t limit, pagetree_code over_code, uint32_t *out);
__attribute__((warn_unused_result)) bool pagetree_read_i32(pagetree_json_cursor *cursor, int32_t *out);
__attribute__((warn_unused_result)) bool pagetree_read_bool(pagetree_json_cursor *cursor, bool *out);
__attribute__((warn_unused_result)) bool pagetree_parse_box(pagetree_json_cursor *cursor, pagetree_box *box);
__attribute__((warn_unused_result)) bool pagetree_size_to_u32(size_t value, uint32_t *out);

__attribute__((warn_unused_result)) bool pagetree_lookup_role(core_str_t text, pagetree_role *role_out);
__attribute__((warn_unused_result)) uint32_t pagetree_name_marks(core_str_t raw);
void pagetree_store_name(pagetree_item *item, core_str_t raw, uint32_t flags);

void pagetree_init_phrases(pagetree_phrase_set *phrases);
__attribute__((warn_unused_result)) bool pagetree_has_phrase(const pagetree_phrase_set *phrases, core_str_t name);

__attribute__((warn_unused_result)) bool pagetree_key_equals(core_str_t key, const char *literal);
__attribute__((warn_unused_result)) bool pagetree_mark_seen(pagetree_json_cursor *cursor, uint32_t *seen, uint32_t bit);
__attribute__((warn_unused_result)) bool pagetree_read_string_token(pagetree_json_cursor *cursor, core_str_t *out);
__attribute__((warn_unused_result)) bool pagetree_parse_item_rest(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc);

__attribute__((warn_unused_result)) bool pagetree_doc_usable(const pagetree_doc *doc);
__attribute__((warn_unused_result)) bool pagetree_box_visible(pagetree_box box);
__attribute__((warn_unused_result)) bool pagetree_boxes_touch(pagetree_box first_box, pagetree_box second_box);
__attribute__((warn_unused_result)) int32_t pagetree_half(int32_t length);
__attribute__((warn_unused_result)) pagetree_find_result pagetree_place_box(pagetree_box box);
__attribute__((warn_unused_result)) bool pagetree_is_covered(const pagetree_doc *doc, uint32_t target_index);
__attribute__((warn_unused_result)) bool pagetree_name_equal(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool pagetree_host_valid(core_str_t host);
__attribute__((warn_unused_result)) bool pagetree_url_bytes_clean(core_str_t url);
__attribute__((warn_unused_result)) bool pagetree_link_valid(core_str_t address);

#endif
