#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

enum { CHANGE_HAS_FIELD = 1u << 0, CHANGE_HAS_VALUE = 1u << 1 };

static bool parse_obj_id(hooks_in_reader *reader, char room[HOOKS_IN_ID_MAX_BYTES],
                         uint32_t *out_len, uint8_t *out_has) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(reader);
        if (kind == JP_END_OBJ) return *out_has != 0;
        if (kind != JP_KEY) return false;
        bool is_id = hooks_in_key_is(&reader->tok, "id");
        kind = hooks_in_next_tok(reader);
        if (is_id) {
            if (!hooks_in_read_id(reader, kind, room, out_len)) return false;
            *out_has = 1;
        } else if (!hooks_in_skip_value(reader, kind)) {
            return false;
        }
    }
}

static bool capture_cmt_text(const hooks_in_reader *reader, core_str_t body, bool is_text,
                             hooks_in_comment_fields *item) {
    uint32_t offset = 0;
    uint32_t length = 0;
    if (!is_text && item->used_text_key != 0) return true;
    if (!hooks_in_raw_content_span(body, reader->tok.offset, &offset, &length)) return false;
    if (length == 0) return true;
    if (!hooks_in_text_hash((const unsigned char *)body.ptr + offset, length, item->text_hash)) return false;
    item->text_offset = offset;
    item->text_len = length;
    item->has_text = 1;
    if (is_text) item->used_text_key = 1;
    return true;
}

static bool read_verb(const hooks_in_reader *reader, jpull_kind_t kind, uint8_t *out_verb) {
    core_str_t text;
    if (!hooks_in_read_str(reader, kind, &text)) return false;
    if (core_str_eq(text, core_str_from_cstr("add"))) {
        *out_verb = HOOKS_IN_VERB_ADD;
        return true;
    }
    if (core_str_eq(text, core_str_from_cstr("edited"))) {
        *out_verb = HOOKS_IN_VERB_EDITED;
        return true;
    }
    if (core_str_eq(text, core_str_from_cstr("remove"))) {
        *out_verb = HOOKS_IN_VERB_REMOVE;
        return true;
    }
    return false;
}

static bool handle_value_id_key(hooks_in_reader *reader, const jpull_tok_t *key, jpull_kind_t kind,
                                hooks_in_comment_fields *item) {
    if (hooks_in_key_is(key, "id") || hooks_in_key_is(key, "comment_id")) {
        if (!hooks_in_read_id(reader, kind, item->comment_id, &item->comment_len)) return false;
        item->has_comment_id = 1;
        return true;
    }
    if (hooks_in_key_is(key, "parent_id")) {
        if (!hooks_in_read_id(reader, kind, item->parent_id, &item->parent_len)) return false;
        item->has_parent = 1;
        return true;
    }
    if (hooks_in_key_is(key, "post_id")) {
        if (!hooks_in_read_id(reader, kind, item->post_id, &item->post_len)) return false;
        item->has_post = 1;
        return true;
    }
    return false;
}

static bool is_value_id_key(const jpull_tok_t *key) {
    return hooks_in_key_is(key, "id") || hooks_in_key_is(key, "comment_id") ||
           hooks_in_key_is(key, "parent_id") || hooks_in_key_is(key, "post_id");
}

static bool read_created_time(const hooks_in_reader *reader, jpull_kind_t kind, hooks_in_comment_fields *item) {
    int64_t raw = 0;
    if (!hooks_in_read_u63(reader, kind, &raw)) return false;
    item->created_utc = hooks_in_normalize_utc(raw);
    item->has_time = 1;
    return true;
}

static bool handle_value_meta_key(hooks_in_reader *reader, const jpull_tok_t *key, jpull_kind_t kind,
                                  hooks_in_comment_fields *item) {
    if (hooks_in_key_is(key, "from")) {
        return kind == JP_BEGIN_OBJ && parse_obj_id(reader, item->from_id, &item->from_len, &item->has_from);
    }
    if (hooks_in_key_is(key, "media")) {
        if (item->has_post != 0) return kind == JP_BEGIN_OBJ && hooks_in_skip_value(reader, kind);
        return kind == JP_BEGIN_OBJ && parse_obj_id(reader, item->post_id, &item->post_len, &item->has_post);
    }
    if (hooks_in_key_is(key, "verb")) return read_verb(reader, kind, &item->verb);
    if (hooks_in_key_is(key, "created_time")) return read_created_time(reader, kind, item);
    return hooks_in_skip_value(reader, kind);
}

static bool handle_value_key(hooks_in_reader *reader, const jpull_tok_t *key, core_str_t body,
                             hooks_in_comment_fields *item) {
    jpull_kind_t kind = hooks_in_next_tok(reader);
    if (is_value_id_key(key)) return handle_value_id_key(reader, key, kind, item);
    if (hooks_in_key_is(key, "text") || hooks_in_key_is(key, "message")) {
        return kind == JP_STRING && capture_cmt_text(reader, body, hooks_in_key_is(key, "text"), item);
    }
    return handle_value_meta_key(reader, key, kind, item);
}

static bool parse_value_obj(hooks_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, work->tmp_key_inner, &work->tmp_tok_inner)) {
            return false;
        }
        if (!handle_value_key(&work->reader, &work->tmp_tok_inner, body, &work->cmt_item)) return false;
    }
}

static core_str_t pick_thread_ref(const hooks_in_comment_fields *item) {
    if (item->has_parent != 0) return (core_str_t){item->parent_id, item->parent_len};
    if (item->has_post != 0) return (core_str_t){item->post_id, item->post_len};
    return (core_str_t){item->comment_id, item->comment_len};
}

static void fill_cmt_ready(sources_message_ready *ready, const uint8_t ext_hash[SOURCES_HASH_BYTES],
                           const uint8_t thread_hash[SOURCES_HASH_BYTES],
                           const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(ready->thread_key_hash, thread_hash, SOURCES_HASH_BYTES);
    memcpy(ready->sender_hash, sender_hash, SOURCES_HASH_BYTES);
}

static void fill_cmt_span(hooks_in_parse_work *work, uint16_t slot, int64_t item_utc,
                          const uint8_t text_hash[SOURCES_HASH_BYTES]) {
    sources_text_span *span = &work->span[slot];
    uint32_t text_len = work->cmt_item.has_text != 0 ? work->cmt_item.text_len : 0U;
    memset(span, 0, sizeof *span);
    memcpy(span->ext_id_hash, work->ready[slot].ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(span->text_hash, text_hash, SOURCES_HASH_BYTES);
    memcpy(span->blob_hash, work->blob_hash, SOURCES_HASH_BYTES);
    span->received_utc = item_utc;
    span->offset = work->cmt_item.has_text != 0 ? work->cmt_item.text_offset : 0U;
    span->raw_bytes = text_len;
    span->text_bytes = text_len;
    span->in_blob = 1;
    span->channel = hooks_in_channel_for(work->product, true);
}

static void fill_cmt_seen(hooks_in_parse_work *work, uint16_t slot, int64_t item_utc,
                          const uint8_t thread_hash[SOURCES_HASH_BYTES]) {
    sources_hook_seen *seen = &work->seen[slot];
    memset(seen, 0, sizeof *seen);
    memcpy(seen->ext_id_hash, work->ready[slot].ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(seen->thread_key_hash, thread_hash, SOURCES_HASH_BYTES);
    seen->item_utc = item_utc;
    seen->window_closes_utc = hooks_in_add_window(item_utc, work->comment_window_s);
    seen->channel = hooks_in_channel_for(work->product, true);
    seen->no_text = work->cmt_item.has_text != 0 ? 0U : 1U;
    seen->edited = work->cmt_item.verb == HOOKS_IN_VERB_EDITED ? 1U : 0U;
}

static bool compute_cmt_ext_hash(const hooks_in_parse_work *work, int64_t item_utc,
                                 const uint8_t text_hash[SOURCES_HASH_BYTES],
                                 uint8_t ext_hash[SOURCES_HASH_BYTES]) {
    core_str_t comment_str = {work->cmt_item.comment_id, work->cmt_item.comment_len};
    if (work->cmt_item.verb == HOOKS_IN_VERB_EDITED) {
        hooks_in_edit_ref ref = {.comment_id = comment_str, .item_utc = item_utc, .product = work->product};
        return hooks_in_comment_edit_hash(&ref, text_hash, ext_hash);
    }
    return hooks_in_comment_add_hash(work->product, comment_str, ext_hash);
}

static void save_deferred_edit(hooks_in_parse_work *work, uint16_t slot, bool defer_edit) {
    work->need_entry_time[slot] = work->cmt_item.has_time == 0 ? 1U : 0U;
    if (!defer_edit) return;
    memcpy(work->edit_ids[slot], work->cmt_item.comment_id, work->cmt_item.comment_len);
    (void)hooks_in_size_to_u16(work->cmt_item.comment_len, HOOKS_IN_ID_MAX_BYTES, &work->edit_id_lens[slot]);
}

static bool cmt_text_hash(const hooks_in_comment_fields *item, uint8_t text_hash[SOURCES_HASH_BYTES]) {
    if (item->has_text != 0) {
        memcpy(text_hash, item->text_hash, SOURCES_HASH_BYTES);
        return true;
    }
    return hooks_in_text_hash(NULL, 0, text_hash);
}

static bool stage_cmt_recipient(hooks_in_parse_work *work, uint16_t slot,
                                  const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    sources_recipient_blob *recipient = &work->recipient[slot];
    if (!hooks_in_segment_ok(work->cmt_item.comment_id, work->cmt_item.comment_len)) return true;
    memset(recipient, 0, sizeof *recipient);
    memcpy(recipient->thread_key_hash, work->ready[slot].thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(recipient->recipient_mark_hash, sender_hash, SOURCES_HASH_BYTES);
    if (!hooks_in_text_hash((const unsigned char *)work->cmt_item.comment_id,
                            work->cmt_item.comment_len, recipient->blob_hash)) {
        return false;
    }
    recipient->blob_bytes = work->cmt_item.comment_len;
    recipient->channel = hooks_in_channel_for(work->product, true);
    work->has_recipient[slot] = 1U;
    return true;
}

static void write_cmt_slot(hooks_in_parse_work *work, uint16_t slot, int64_t item_utc,
                           const uint8_t text_hash[SOURCES_HASH_BYTES]) {
    bool defer_edit = work->cmt_item.has_time == 0 && work->cmt_item.verb == HOOKS_IN_VERB_EDITED;
    memcpy(work->ready[slot].text_hash, text_hash, SOURCES_HASH_BYTES);
    work->ready[slot].text_bytes = work->cmt_item.has_text != 0 ? work->cmt_item.text_len : 0U;
    work->ready[slot].channel = hooks_in_channel_for(work->product, true);
    fill_cmt_span(work, slot, item_utc, text_hash);
    fill_cmt_seen(work, slot, item_utc, work->ready[slot].thread_key_hash);
    save_deferred_edit(work, slot, defer_edit);
    if (work->cmt_item.has_text == 0) work->ended.no_text = hooks_in_sat_inc16(work->ended.no_text);
    work->ended.accepted = hooks_in_sat_inc16(slot);
}

static bool stage_cmt_accepted(const hooks_in_book *book, hooks_in_parse_work *work,
                               const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    int64_t item_utc = work->cmt_item.has_time != 0 ? work->cmt_item.created_utc : work->arrived_utc;
    bool defer_edit = work->cmt_item.has_time == 0 && work->cmt_item.verb == HOOKS_IN_VERB_EDITED;
    if (!cmt_text_hash(&work->cmt_item, work->tmp_text_hash)) return false;
    if (!hooks_in_thread_hash(work->product, pick_thread_ref(&work->cmt_item), work->tmp_thread_hash)) return false;
    if (!compute_cmt_ext_hash(work, item_utc, work->tmp_text_hash, work->tmp_ext_hash)) return false;
    if (!defer_edit &&
        (hooks_in_dedup_seen(book, work->tmp_ext_hash) || hooks_in_seen_in_work(work, work->tmp_ext_hash))) {
        work->ended.duplicate = hooks_in_sat_inc16(work->ended.duplicate);
        return true;
    }
    fill_cmt_ready(&work->ready[work->ended.accepted], work->tmp_ext_hash, work->tmp_thread_hash, sender_hash);
    if (!stage_cmt_recipient(work, work->ended.accepted, sender_hash)) return false;
    write_cmt_slot(work, work->ended.accepted, item_utc, work->tmp_text_hash);
    return true;
}

static bool check_cmt_drop(const hooks_in_book *book, hooks_in_parse_work *work,
                           uint8_t sender_hash[SOURCES_HASH_BYTES], bool *out_dropped) {
    const hooks_in_comment_fields *item = &work->cmt_item;
    *out_dropped = true;
    if (item->verb == HOOKS_IN_VERB_REMOVE) {
        work->ended.removed = hooks_in_sat_inc16(work->ended.removed);
        return true;
    }
    if (!hooks_in_account_hash((core_str_t){item->from_id, item->from_len}, sender_hash)) return false;
    if (hooks_in_account_allowed(book, work->product, sender_hash)) {
        work->ended.own_sender = hooks_in_sat_inc16(work->ended.own_sender);
        return true;
    }
    *out_dropped = false;
    return true;
}

static bool finalize_cmt_item(const hooks_in_book *book, hooks_in_parse_work *work, bool has_field, bool has_value) {
    const hooks_in_comment_fields *item = &work->cmt_item;
    bool dropped = false;
    if (!has_field || !has_value || item->has_comment_id == 0) return false;
    if (item->verb != HOOKS_IN_VERB_REMOVE && item->has_from == 0) return false;
    if (work->items_seen >= SOURCES_HOOK_ITEMS_MAX) {
        work->ended.cut = hooks_in_sat_inc16(work->ended.cut);
        return true;
    }
    work->items_seen = hooks_in_sat_inc16(work->items_seen);
    if (!check_cmt_drop(book, work, work->tmp_sender_hash, &dropped)) return false;
    return dropped ? true : stage_cmt_accepted(book, work, work->tmp_sender_hash);
}

static bool field_allowed(const hooks_in_reader *reader, jpull_kind_t kind) {
    core_str_t text;
    if (!hooks_in_read_str(reader, kind, &text)) return false;
    return core_str_eq(text, core_str_from_cstr("comments")) || core_str_eq(text, core_str_from_cstr("feed"));
}

static bool handle_change_key(hooks_in_parse_work *work, const jpull_tok_t *key,
                              core_str_t body, uint8_t *flags) {
    jpull_kind_t kind = hooks_in_next_tok(&work->reader);
    if (hooks_in_key_is(key, "field")) {
        if (!field_allowed(&work->reader, kind)) return false;
        *flags |= CHANGE_HAS_FIELD;
        return true;
    }
    if (hooks_in_key_is(key, "value")) {
        if (kind != JP_BEGIN_OBJ || !parse_value_obj(work, body)) return false;
        *flags |= CHANGE_HAS_VALUE;
        return true;
    }
    return hooks_in_skip_value(&work->reader, kind);
}

bool hooks_in_parse_change_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    uint8_t flags = 0;
    memset(&work->cmt_item, 0, sizeof work->cmt_item);
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, work->tmp_key_outer, &work->tmp_tok_outer)) {
            return false;
        }
        if (!handle_change_key(work, &work->tmp_tok_outer, body, &flags)) return false;
    }
    return finalize_cmt_item(book, work, (flags & CHANGE_HAS_FIELD) != 0, (flags & CHANGE_HAS_VALUE) != 0);
}
