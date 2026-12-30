#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

static bool parse_id_field_obj(hooks_in_reader *reader, char room[HOOKS_IN_ID_MAX_BYTES],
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

static bool parse_recipient_obj(hooks_in_reader *reader, uint8_t *out_has) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(reader);
        if (kind == JP_END_OBJ) return *out_has != 0;
        if (kind != JP_KEY) return false;
        bool is_id = hooks_in_key_is(&reader->tok, "id");
        kind = hooks_in_next_tok(reader);
        if (is_id) {
            core_str_t text;
            if (!hooks_in_read_str(reader, kind, &text) || text.len == 0 || text.len > HOOKS_IN_ID_MAX_BYTES) {
                return false;
            }
            *out_has = 1;
        } else if (!hooks_in_skip_value(reader, kind)) {
            return false;
        }
    }
}

static bool capture_dm_text(const hooks_in_reader *reader, core_str_t body, hooks_in_dm_fields *item) {
    uint32_t offset = 0;
    uint32_t length = 0;
    if (!hooks_in_raw_content_span(body, reader->tok.offset, &offset, &length)) return false;
    if (length == 0) return true;
    if (!hooks_in_text_hash((const unsigned char *)body.ptr + offset, length, item->text_hash)) return false;
    item->text_offset = offset;
    item->text_len = length;
    item->has_text = 1;
    return true;
}

static bool handle_message_key(hooks_in_reader *reader, const jpull_tok_t *key,
                               core_str_t body, hooks_in_dm_fields *item) {
    jpull_kind_t kind = hooks_in_next_tok(reader);
    if (hooks_in_key_is(key, "mid")) {
        if (!hooks_in_read_id(reader, kind, item->mid, &item->mid_len)) return false;
        item->has_mid = 1;
        return true;
    }
    if (hooks_in_key_is(key, "text")) return kind == JP_STRING && capture_dm_text(reader, body, item);
    if (hooks_in_key_is(key, "is_echo")) {
        if (kind != JP_TRUE && kind != JP_FALSE) return false;
        item->is_echo = kind == JP_TRUE ? 1U : 0U;
        return true;
    }
    return hooks_in_skip_value(reader, kind);
}

static bool parse_message_obj(hooks_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, work->tmp_key_inner, &work->tmp_tok_inner)) {
            return false;
        }
        if (!handle_message_key(&work->reader, &work->tmp_tok_inner, body, &work->dm_item)) return false;
    }
}

static bool handle_dm_key(hooks_in_parse_work *work, const jpull_tok_t *key, core_str_t body) {
    hooks_in_dm_fields *item = &work->dm_item;
    jpull_kind_t kind = hooks_in_next_tok(&work->reader);
    if (hooks_in_key_is(key, "sender")) {
        return kind == JP_BEGIN_OBJ &&
               parse_id_field_obj(&work->reader, item->sender_id, &item->sender_len, &item->has_sender);
    }
    if (hooks_in_key_is(key, "recipient")) {
        return kind == JP_BEGIN_OBJ && parse_recipient_obj(&work->reader, &item->has_recipient);
    }
    if (hooks_in_key_is(key, "timestamp")) {
        if (!hooks_in_read_u63(&work->reader, kind, &item->timestamp_ms)) return false;
        item->has_time = 1;
        return true;
    }
    if (hooks_in_key_is(key, "message")) return kind == JP_BEGIN_OBJ && parse_message_obj(work, body);
    return hooks_in_skip_value(&work->reader, kind);
}

static void fill_dm_ready(sources_message_ready *ready, const uint8_t ext_hash[SOURCES_HASH_BYTES],
                          const uint8_t sender_hash[SOURCES_HASH_BYTES],
                          const uint8_t text_hash[SOURCES_HASH_BYTES]) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(ready->thread_key_hash, sender_hash, SOURCES_HASH_BYTES);
    memcpy(ready->text_hash, text_hash, SOURCES_HASH_BYTES);
    memcpy(ready->sender_hash, sender_hash, SOURCES_HASH_BYTES);
}

static void fill_dm_span(hooks_in_parse_work *work, uint16_t slot,
                         const uint8_t ext_hash[SOURCES_HASH_BYTES],
                         const uint8_t text_hash[SOURCES_HASH_BYTES]) {
    sources_text_span *span = &work->span[slot];
    uint32_t text_len = work->dm_item.has_text != 0 ? work->dm_item.text_len : 0U;
    memset(span, 0, sizeof *span);
    memcpy(span->ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(span->text_hash, text_hash, SOURCES_HASH_BYTES);
    memcpy(span->blob_hash, work->blob_hash, SOURCES_HASH_BYTES);
    span->received_utc = work->dm_item.timestamp_ms / CORE_MILLIS_PER_SECOND;
    span->offset = work->dm_item.has_text != 0 ? work->dm_item.text_offset : 0U;
    span->raw_bytes = text_len;
    span->text_bytes = text_len;
    span->in_blob = 1;
    span->channel = hooks_in_channel_for(work->product, false);
}

static void fill_dm_seen(hooks_in_parse_work *work, uint16_t slot,
                         const uint8_t ext_hash[SOURCES_HASH_BYTES],
                         const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    sources_hook_seen *seen = &work->seen[slot];
    int64_t item_utc = work->dm_item.timestamp_ms / CORE_MILLIS_PER_SECOND;
    memset(seen, 0, sizeof *seen);
    memcpy(seen->ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(seen->thread_key_hash, sender_hash, SOURCES_HASH_BYTES);
    seen->item_utc = item_utc;
    seen->window_closes_utc = hooks_in_add_window(item_utc, work->dm_window_s);
    seen->channel = hooks_in_channel_for(work->product, false);
    seen->no_text = work->dm_item.has_text != 0 ? 0U : 1U;
}

static bool dm_text_hash(const hooks_in_dm_fields *item, uint8_t text_hash[SOURCES_HASH_BYTES]) {
    if (item->has_text != 0) {
        memcpy(text_hash, item->text_hash, SOURCES_HASH_BYTES);
        return true;
    }
    return hooks_in_text_hash(NULL, 0, text_hash);
}

static bool stage_dm_recipient(hooks_in_parse_work *work, uint16_t slot,
                               const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    uint8_t sender_room[HOOKS_IN_ID_MAX_BYTES];
    sources_recipient_blob *recipient = &work->recipient[slot];
    if (!hooks_in_segment_ok(work->dm_item.sender_id, work->dm_item.sender_len)) return true;
    memset(recipient, 0, sizeof *recipient);
    memcpy(recipient->thread_key_hash, work->ready[slot].thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(recipient->recipient_mark_hash, sender_hash, SOURCES_HASH_BYTES);
    memcpy(sender_room, work->dm_item.sender_id, work->dm_item.sender_len);
    if (!hooks_in_text_hash(sender_room, work->dm_item.sender_len, recipient->blob_hash)) return false;
    recipient->blob_bytes = work->dm_item.sender_len;
    recipient->channel = hooks_in_channel_for(work->product, false);
    work->has_recipient[slot] = 1U;
    return true;
}

static bool stage_dm_accepted(const hooks_in_book *book, hooks_in_parse_work *work,
                              const uint8_t sender_hash[SOURCES_HASH_BYTES]) {
    uint16_t slot = work->ended.accepted;
    core_str_t mid_str = {work->dm_item.mid, work->dm_item.mid_len};
    if (!hooks_in_dm_ext_hash(work->product, mid_str, work->tmp_ext_hash)) return false;
    if (hooks_in_dedup_seen(book, work->tmp_ext_hash) || hooks_in_seen_in_work(work, work->tmp_ext_hash)) {
        work->ended.duplicate = hooks_in_sat_inc16(work->ended.duplicate);
        return true;
    }
    if (!dm_text_hash(&work->dm_item, work->tmp_text_hash)) return false;
    fill_dm_ready(&work->ready[slot], work->tmp_ext_hash, sender_hash, work->tmp_text_hash);
    work->ready[slot].text_bytes = work->dm_item.has_text != 0 ? work->dm_item.text_len : 0U;
    work->ready[slot].channel = hooks_in_channel_for(work->product, false);
    if (!stage_dm_recipient(work, slot, sender_hash)) return false;
    fill_dm_span(work, slot, work->tmp_ext_hash, work->tmp_text_hash);
    fill_dm_seen(work, slot, work->tmp_ext_hash, sender_hash);
    if (work->dm_item.has_text == 0) work->ended.no_text = hooks_in_sat_inc16(work->ended.no_text);
    work->ended.accepted = hooks_in_sat_inc16(slot);
    return true;
}

static bool check_dm_drop(const hooks_in_book *book, hooks_in_parse_work *work,
                          uint8_t sender_hash[SOURCES_HASH_BYTES], bool *out_dropped) {
    const hooks_in_dm_fields *item = &work->dm_item;
    *out_dropped = true;
    if (item->is_echo != 0) {
        work->ended.echo = hooks_in_sat_inc16(work->ended.echo);
        return true;
    }
    if (!hooks_in_account_hash((core_str_t){item->sender_id, item->sender_len}, sender_hash)) return false;
    if (hooks_in_account_allowed(book, work->product, sender_hash)) {
        work->ended.own_sender = hooks_in_sat_inc16(work->ended.own_sender);
        return true;
    }
    *out_dropped = false;
    return true;
}

static bool finalize_dm_item(const hooks_in_book *book, hooks_in_parse_work *work) {
    const hooks_in_dm_fields *item = &work->dm_item;
    bool dropped = false;
    if (item->has_sender == 0 || item->has_recipient == 0 || item->has_time == 0 || item->has_mid == 0) {
        return false;
    }
    if (work->items_seen >= SOURCES_HOOK_ITEMS_MAX) {
        work->ended.cut = hooks_in_sat_inc16(work->ended.cut);
        return true;
    }
    work->items_seen = hooks_in_sat_inc16(work->items_seen);
    if (!check_dm_drop(book, work, work->tmp_sender_hash, &dropped)) return false;
    return dropped ? true : stage_dm_accepted(book, work, work->tmp_sender_hash);
}

bool hooks_in_parse_dm_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    memset(&work->dm_item, 0, sizeof work->dm_item);
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, work->tmp_key_outer, &work->tmp_tok_outer)) {
            return false;
        }
        if (!handle_dm_key(work, &work->tmp_tok_outer, body)) return false;
    }
    return finalize_dm_item(book, work);
}
