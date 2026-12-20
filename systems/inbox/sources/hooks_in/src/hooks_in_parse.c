#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

bool hooks_in_seen_in_work(const hooks_in_parse_work *work, const uint8_t ext_id_hash[SOURCES_HASH_BYTES]) {
    uint16_t count = work->ended.accepted;
    for (uint16_t index = 0; index < count; index++) {
        if (memcmp(work->ready[index].ext_id_hash, ext_id_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

static bool seen_before_slot(const hooks_in_parse_work *work, uint16_t limit,
                             const uint8_t ext_id_hash[SOURCES_HASH_BYTES]) {
    for (uint16_t index = 0; index < limit; index++) {
        if (memcmp(work->ready[index].ext_id_hash, ext_id_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

static void move_slot(hooks_in_parse_work *work, uint16_t dst, uint16_t src) {
    if (dst == src) return;
    work->ready[dst] = work->ready[src];
    work->span[dst] = work->span[src];
    work->seen[dst] = work->seen[src];
    work->need_entry_time[dst] = work->need_entry_time[src];
    work->edit_id_lens[dst] = work->edit_id_lens[src];
    if (work->edit_id_lens[src] > 0) {
        memcpy(work->edit_ids[dst], work->edit_ids[src], work->edit_id_lens[src]);
    }
}

static bool rehash_deferred_edit(const hooks_in_book *book, hooks_in_parse_work *work,
                                 uint16_t src, uint16_t dst) {
    uint8_t ext_hash[SOURCES_HASH_BYTES];
    hooks_in_edit_ref ref = {.comment_id = {work->edit_ids[src], work->edit_id_lens[src]},
                             .item_utc = work->entry.entry_utc,
                             .product = work->product};
    if (!hooks_in_comment_edit_hash(&ref, work->ready[src].text_hash, ext_hash)) return true;
    memcpy(work->ready[src].ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(work->span[src].ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    memcpy(work->seen[src].ext_id_hash, ext_hash, SOURCES_HASH_BYTES);
    if (hooks_in_dedup_seen(book, ext_hash) || seen_before_slot(work, dst, ext_hash)) {
        work->ended.duplicate = hooks_in_sat_inc16(work->ended.duplicate);
        if (work->seen[src].no_text != 0 && work->ended.no_text > 0) work->ended.no_text -= 1U;
        return true;
    }
    return false;
}

static bool resolve_deferred_slot(const hooks_in_book *book, hooks_in_parse_work *work, uint16_t src, uint16_t dst) {
    int64_t entry_utc = work->entry.entry_utc;
    if (work->need_entry_time[src] != 0) {
        work->span[src].received_utc = entry_utc;
        work->seen[src].item_utc = entry_utc;
        work->seen[src].window_closes_utc = hooks_in_add_window(entry_utc, work->comment_window_s);
        if (work->seen[src].edited != 0 && rehash_deferred_edit(book, work, src, dst)) return true;
    }
    move_slot(work, dst, src);
    return false;
}

static bool finalize_entry(const hooks_in_book *book, hooks_in_parse_work *work) {
    hooks_in_entry_info *entry = &work->entry;
    uint16_t write_idx = entry->saved_accepted;
    uint16_t end_idx = work->ended.accepted;
    if (entry->has_id == 0 || entry->has_time == 0) return false;
    if (entry->has_messaging == 0 && entry->has_changes == 0) return false;
    if (!hooks_in_account_allowed(book, work->product, entry->account_hash)) {
        work->ended = entry->saved_ended;
        work->items_seen = entry->saved_items;
        work->ended.wrong_account = hooks_in_sat_inc16(work->ended.wrong_account);
        return true;
    }
    for (uint16_t read_idx = entry->saved_accepted; read_idx < end_idx; read_idx++) {
        if (!resolve_deferred_slot(book, work, read_idx, write_idx)) write_idx += 1U;
    }
    work->ended.accepted = write_idx;
    return true;
}

static bool read_entry_id(hooks_in_parse_work *work, jpull_kind_t kind) {
    char room[HOOKS_IN_ID_MAX_BYTES];
    uint32_t len = 0;
    if (!hooks_in_read_id(&work->reader, kind, room, &len)) return false;
    if (!hooks_in_account_hash((core_str_t){room, len}, work->entry.account_hash)) return false;
    work->entry.has_id = 1;
    return true;
}

static bool read_entry_time(hooks_in_parse_work *work, jpull_kind_t kind) {
    int64_t raw = 0;
    if (!hooks_in_read_u63(&work->reader, kind, &raw)) return false;
    work->entry.entry_utc = hooks_in_normalize_utc(raw);
    work->entry.has_time = 1;
    return true;
}

static bool parse_messaging_array(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ) return false;
        if (!hooks_in_parse_dm_obj(book, work, body)) return false;
    }
}

static bool parse_changes_array(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ) return false;
        if (!hooks_in_parse_change_obj(book, work, body)) return false;
    }
}

static bool handle_entry_key(const hooks_in_book *book, hooks_in_parse_work *work,
                             const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = hooks_in_next_tok(&work->reader);
    if (hooks_in_key_is(key, "id")) return read_entry_id(work, kind);
    if (hooks_in_key_is(key, "time")) return read_entry_time(work, kind);
    if (hooks_in_key_is(key, "messaging")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->entry.has_messaging = 1;
        return parse_messaging_array(book, work, body);
    }
    if (hooks_in_key_is(key, "changes")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->entry.has_changes = 1;
        return parse_changes_array(book, work, body);
    }
    return hooks_in_skip_value(&work->reader, kind);
}

static bool parse_entry_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    char key_room[HOOKS_IN_KEY_MAX_BYTES];
    jpull_tok_t key;
    memset(&work->entry, 0, sizeof work->entry);
    work->entry.saved_ended = work->ended;
    work->entry.saved_accepted = work->ended.accepted;
    work->entry.saved_items = work->items_seen;
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, key_room, &key)) return false;
        if (!handle_entry_key(book, work, &key, body)) return false;
    }
    return finalize_entry(book, work);
}

static bool parse_entry_array(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ) return false;
        if (!parse_entry_obj(book, work, body)) return false;
    }
}

static bool object_matches_product(const hooks_in_reader *reader, jpull_kind_t kind, uint8_t product) {
    core_str_t text;
    const char *expected = product == SOURCES_HOOK_PRODUCT_PAGE ? "page" : "instagram";
    if (!hooks_in_read_str(reader, kind, &text)) return false;
    return core_str_eq(text, core_str_from_cstr(expected));
}

static bool handle_root_key(const hooks_in_book *book, hooks_in_parse_work *work,
                            const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = hooks_in_next_tok(&work->reader);
    if (hooks_in_key_is(key, "object")) {
        if (!object_matches_product(&work->reader, kind, work->product)) return false;
        work->has_object = 1;
        return true;
    }
    if (hooks_in_key_is(key, "entry")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->has_entry = 1;
        return parse_entry_array(book, work, body);
    }
    return hooks_in_skip_value(&work->reader, kind);
}

bool hooks_in_parse_body(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    char key_room[HOOKS_IN_KEY_MAX_BYTES];
    jpull_tok_t key;
    if (!hooks_in_reader_open(&work->reader, body)) return false;
    if (hooks_in_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, key_room, &key)) return false;
        if (!handle_root_key(book, work, &key, body)) return false;
    }
    if (hooks_in_next_tok(&work->reader) != JP_END) return false;
    return work->has_object != 0 && work->has_entry != 0;
}
