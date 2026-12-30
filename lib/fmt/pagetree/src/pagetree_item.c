#include <string.h>

#include "lib/fmt/pagetree/src/pagetree_internal.h"

enum {
    ITEM_ROLE = 1u << 0,
    ITEM_NAME = 1u << 1,
    ITEM_BOX = 1u << 2,
    ITEM_FOCUSED = 1u << 3,
    ITEM_EDITABLE = 1u << 4,
    ITEM_ENABLED = 1u << 5,
    ITEM_CHECKED = 1u << 6,
    ITEM_SELECTED = 1u << 7,
    ITEM_TEXT = 1u << 8,
    ITEM_HOST = 1u << 9,
    ITEM_TO = 1u << 10,
    ITEM_HIT = 1u << 11,
    ITEM_REQUIRED = ITEM_ROLE | ITEM_NAME | ITEM_BOX
};

typedef struct pagetree_item_ctx {
    pagetree_doc *doc;
    const pagetree_phrase_set *phrases;
    uint32_t seen;
    bool challenge;
} pagetree_item_ctx;

typedef struct pagetree_flag_entry {
    const char *name;
    uint32_t seen_bit;
    uint32_t flag_bit;
} pagetree_flag_entry;

static const pagetree_flag_entry pagetree_flag_entries[] = {
    {"focused", ITEM_FOCUSED, PAGETREE_FLAG_FOCUSED},
    {"editable", ITEM_EDITABLE, PAGETREE_FLAG_EDITABLE},
    {"enabled", ITEM_ENABLED, PAGETREE_FLAG_ENABLED},
    {"checked", ITEM_CHECKED, PAGETREE_FLAG_CHECKED},
    {"selected", ITEM_SELECTED, PAGETREE_FLAG_SELECTED}
};

static bool pagetree_parse_item_role(pagetree_json_cursor *cursor, pagetree_item *item) {
    core_str_t role_text = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &role_text)) {
        return false;
    }
    if (!pagetree_lookup_role(role_text, &item->role)) {
        cursor->error = PAGETREE_E_BAD_ROLE;
        return false;
    }
    return true;
}

static bool pagetree_parse_item_name(pagetree_json_cursor *cursor, pagetree_item_ctx *ctx, pagetree_item *item) {
    core_str_t name_text = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &name_text)) {
        return false;
    }
    ctx->challenge = pagetree_has_phrase(ctx->phrases, name_text);
    pagetree_store_name(item, name_text, pagetree_name_marks(name_text));
    return true;
}

static bool pagetree_parse_item_host(pagetree_json_cursor *cursor, pagetree_item *item) {
    core_str_t host_text = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &host_text)) {
        return false;
    }
    uint32_t host_len = 0u;
    bool valid = pagetree_host_valid(host_text) && pagetree_size_to_u32(host_text.len, &host_len) &&
                 host_len <= (uint32_t)PAGETREE_HOST_MAX;
    if (!valid) {
        item->has_host = false;
        item->host_len = 0u;
        return true;
    }
    memcpy(item->host, host_text.ptr, host_text.len);
    item->host_len = host_len;
    item->has_host = true;
    return true;
}

static bool pagetree_keep_string(pagetree_json_cursor *cursor, pagetree_doc *doc, core_str_t text, uint32_t *offset) {
    size_t remain = (size_t)PAGETREE_TEXT_MAX - (size_t)doc->text_used;
    uint32_t add_len = 0u;
    if (text.len > remain || !pagetree_size_to_u32(text.len, &add_len)) {
        cursor->error = PAGETREE_E_TEXT_LIMIT;
        return false;
    }
    *offset = doc->text_used;
    if (add_len > 0u) {
        memcpy(doc->text_pool + doc->text_used, text.ptr, text.len);
        doc->text_used += add_len;
    }
    return true;
}

static bool pagetree_parse_item_text(pagetree_json_cursor *cursor, pagetree_doc *doc, pagetree_item *item) {
    core_str_t text = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &text) || !pagetree_keep_string(cursor, doc, text, &item->text_offset)) {
        return false;
    }
    item->text_len = doc->text_used - item->text_offset;
    item->has_text = true;
    return true;
}

static bool pagetree_parse_item_to(pagetree_json_cursor *cursor, pagetree_doc *doc, pagetree_item *item) {
    core_str_t address = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &address)) {
        return false;
    }
    if (!pagetree_link_valid(address)) {
        cursor->error = PAGETREE_E_BAD_LINK;
        return false;
    }
    if (!pagetree_keep_string(cursor, doc, address, &item->to_offset)) {
        return false;
    }
    item->to_len = doc->text_used - item->to_offset;
    item->has_to = true;
    return true;
}

static bool pagetree_parse_flag_member(pagetree_json_cursor *cursor, pagetree_item *item, uint32_t bit) {
    bool flag_value = false;
    if (!pagetree_read_bool(cursor, &flag_value)) {
        return false;
    }
    item->present_flags |= bit;
    if (flag_value) {
        item->flags |= bit;
    }
    return true;
}

static bool pagetree_item_flag_key(core_str_t key, uint32_t *seen_bit, uint32_t *flag_bit) {
    for (size_t index = 0u; index < sizeof pagetree_flag_entries / sizeof pagetree_flag_entries[0]; index++) {
        if (pagetree_key_equals(key, pagetree_flag_entries[index].name)) {
            *seen_bit = pagetree_flag_entries[index].seen_bit;
            *flag_bit = pagetree_flag_entries[index].flag_bit;
            return true;
        }
    }
    return false;
}

static bool pagetree_parse_item_hit(pagetree_json_cursor *cursor, const pagetree_doc *doc, pagetree_item *item) {
    bool hit = false;
    if (!doc->has_at || !pagetree_read_bool(cursor, &hit) || !hit) {
        cursor->error = PAGETREE_E_BAD_HIT;
        return false;
    }
    item->hit = true;
    return true;
}

static bool pagetree_item_mark_member(pagetree_json_cursor *cursor, pagetree_item_ctx *ctx, pagetree_item *item) {
    core_str_t key = cursor->token.text;
    if (pagetree_key_equals(key, "hit")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_HIT) && pagetree_parse_item_hit(cursor, ctx->doc, item);
    }
    uint32_t seen_bit = 0u;
    uint32_t flag_bit = 0u;
    if (pagetree_item_flag_key(key, &seen_bit, &flag_bit)) {
        return pagetree_mark_seen(cursor, &ctx->seen, seen_bit) && pagetree_parse_flag_member(cursor, item, flag_bit);
    }
    cursor->error = PAGETREE_E_UNKNOWN_MEMBER;
    return false;
}

static bool pagetree_item_opt_member(pagetree_json_cursor *cursor, pagetree_item_ctx *ctx) {
    core_str_t key = cursor->token.text;
    pagetree_item *item = &ctx->doc->items[ctx->doc->item_count];
    if (pagetree_key_equals(key, "text")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_TEXT) && pagetree_parse_item_text(cursor, ctx->doc, item);
    }
    if (pagetree_key_equals(key, "host")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_HOST) && pagetree_parse_item_host(cursor, item);
    }
    if (pagetree_key_equals(key, "to")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_TO) && pagetree_parse_item_to(cursor, ctx->doc, item);
    }
    return pagetree_item_mark_member(cursor, ctx, item);
}

static bool pagetree_item_member(pagetree_json_cursor *cursor, pagetree_item_ctx *ctx) {
    core_str_t key = cursor->token.text;
    pagetree_item *item = &ctx->doc->items[ctx->doc->item_count];
    if (pagetree_key_equals(key, "page")) {
        cursor->error = PAGETREE_E_SECOND_PAGE;
        return false;
    }
    if (pagetree_key_equals(key, "role")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_ROLE) && pagetree_parse_item_role(cursor, item);
    }
    if (pagetree_key_equals(key, "name")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_NAME) && pagetree_parse_item_name(cursor, ctx, item);
    }
    if (pagetree_key_equals(key, "box")) {
        return pagetree_mark_seen(cursor, &ctx->seen, ITEM_BOX) && pagetree_parse_box(cursor, &item->box);
    }
    return pagetree_item_opt_member(cursor, ctx);
}

static void pagetree_record_blockers(pagetree_doc *doc, uint32_t item_index, bool challenge) {
    const pagetree_item *item = &doc->items[item_index];
    if (item->role == PAGETREE_ROLE_PASSWORD && !doc->password_seen) {
        doc->password_seen = true;
        doc->password_item = item_index;
    }
    if (challenge && !doc->challenge_seen) {
        doc->challenge_seen = true;
        doc->challenge_item = item_index;
    }
    bool is_dialog = item->role == PAGETREE_ROLE_ALERT || item->role == PAGETREE_ROLE_DIALOG;
    if (is_dialog && pagetree_box_visible(item->box) && !doc->dialog_seen) {
        doc->dialog_seen = true;
        doc->dialog_item = item_index;
    }
}

static bool pagetree_finish_item(pagetree_json_cursor *cursor, pagetree_item_ctx *ctx) {
    if ((ctx->seen & ITEM_REQUIRED) != ITEM_REQUIRED) {
        cursor->error = PAGETREE_E_MISSING_MEMBER;
        return false;
    }
    uint32_t item_index = ctx->doc->item_count;
    if ((ctx->seen & ITEM_HOST) != 0u && ctx->doc->items[item_index].role != PAGETREE_ROLE_FRAME) {
        cursor->error = PAGETREE_E_UNKNOWN_MEMBER;
        return false;
    }
    if ((ctx->seen & ITEM_TO) != 0u && ctx->doc->items[item_index].role != PAGETREE_ROLE_LINK) {
        cursor->error = PAGETREE_E_BAD_LINK;
        return false;
    }
    pagetree_record_blockers(ctx->doc, item_index, ctx->challenge);
    ctx->doc->item_count++;
    return pagetree_next_token(cursor) == JP_END;
}

bool pagetree_parse_item_rest(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc) {
    if (doc->item_count >= reader->expected_items) {
        cursor->error = PAGETREE_E_BAD_COUNT;
        return false;
    }
    pagetree_item_ctx ctx = {doc, &reader->phrases, 0u, false};
    if (!pagetree_item_member(cursor, &ctx)) {
        return false;
    }
    for (;;) {
        jpull_kind_t kind = pagetree_next_token(cursor);
        if (kind == JP_END_OBJ) {
            return pagetree_finish_item(cursor, &ctx);
        }
        if (kind != JP_KEY || !pagetree_item_member(cursor, &ctx)) {
            return false;
        }
    }
}
