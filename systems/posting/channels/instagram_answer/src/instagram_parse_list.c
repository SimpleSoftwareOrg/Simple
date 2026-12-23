#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

enum {
    LIST_EXPECT_NONE = 0,
    LIST_EXPECT_DATA = 1,
    LIST_EXPECT_ID = 2,
    LIST_EXPECT_CAPTION = 3,
    LIST_EXPECT_TIME = 4,
    LIST_EXPECT_LINK = 5,
    LIST_ROWS_ASKED = 10
};

typedef instagram_list_item list_item;
typedef instagram_list_walk list_walk;

static bool caption_matches(const instagram_check_target *target, core_str_t caption) {
    size_t want = target->prefix_bytes;
    if (want == 0 || want > INSTAGRAM_CHECK_PREFIX_BYTES) return false;
    if (want == INSTAGRAM_CHECK_PREFIX_BYTES) {
        if (caption.len < want) return false;
        return memcmp(caption.ptr, target->prefix, want) == 0;
    }
    if (caption.len != want) return false;
    return memcmp(caption.ptr, target->prefix, want) == 0;
}

static bool item_text_matches(list_walk *walk, const list_item *item) {
    if (item->bad_field != 0 || item->has_id == 0 || item->has_time == 0) {
        walk->had_unsure = 1;
        return false;
    }
    if (item->utc < walk->target->start_utc) return false;
    if (item->has_caption == 0) walk->had_unsure = 1;
    return item->has_caption != 0 && item->caption_match != 0;
}

static bool is_found_item(const list_walk *walk) {
    const instagram_list_verdict *dest = walk->dest;
    return walk->found != 0 && dest->remote_bytes == walk->item.id_bytes && memcmp(dest->remote_id, walk->item.remote_id, dest->remote_bytes) == 0;
}

static void take_item(list_walk *walk) {
    const list_item *item = &walk->item;
    walk->found = 1;
    walk->dest->remote_bytes = item->id_bytes;
    memcpy(walk->dest->remote_id, item->remote_id, item->id_bytes);
    walk->dest->permalink_bytes = item->permalink_bytes;
    if (item->permalink_bytes > 0) memcpy(walk->dest->permalink, item->permalink, item->permalink_bytes);
}

static void finish_item(list_walk *walk) {
    const list_item *item = &walk->item;
    chan_whose_kind whose = CHAN_WHOSE_OPEN;
    walk->rows += 1u;
    if (item->has_id != 0) whose = chan_whose_of(&walk->look, (core_str_t){item->remote_id, item->id_bytes});
    if (whose == CHAN_WHOSE_OTHER || walk->is_own != 0) return;
    if (whose != CHAN_WHOSE_OWN && !item_text_matches(walk, item)) return;
    if (is_found_item(walk)) return;
    if (whose == CHAN_WHOSE_MAYBE || walk->found != 0) walk->is_doubtful = 1;
    walk->is_own = whose == CHAN_WHOSE_OWN ? 1u : 0u;
    take_item(walk);
}

static void store_item_id(list_item *item, const jpull_tok_t *tok) {
    if (item->has_id != 0 || tok->overlong || !instagram_container_id_valid(tok->text, INSTAGRAM_MEDIA_ID_MAX)) {
        item->bad_field = 1;
        return;
    }
    item->id_bytes = posting_media_to_u8(tok->text.len);
    memcpy(item->remote_id, tok->text.ptr, tok->text.len);
    item->has_id = 1;
}

static void store_item_link(list_item *item, const jpull_tok_t *tok) {
    if (tok->overlong || tok->text.len > INSTAGRAM_PERMALINK_MAX) return;
    if (!core_str_starts_with(tok->text, core_str_from_cstr("https://"))) return;
    item->permalink_bytes = posting_media_to_u16(tok->text.len);
    memcpy(item->permalink, tok->text.ptr, tok->text.len);
}

static void store_item_time(list_item *item, const jpull_tok_t *tok) {
    if (item->has_time != 0 || tok->overlong || !instagram_parse_iso_utc(tok->text, &item->utc)) {
        item->bad_field = 1;
        return;
    }
    item->has_time = 1;
}

static void store_item_str(list_walk *walk, const jpull_tok_t *tok) {
    if (walk->expect == LIST_EXPECT_ID) store_item_id(&walk->item, tok);
    else if (walk->expect == LIST_EXPECT_LINK) store_item_link(&walk->item, tok);
    else if (walk->expect == LIST_EXPECT_TIME) store_item_time(&walk->item, tok);
    else if (walk->expect == LIST_EXPECT_CAPTION) {
        if (walk->item.has_caption != 0 || tok->overlong) { walk->item.bad_field = 1; return; }
        walk->item.has_caption = 1;
        walk->item.caption_match = caption_matches(walk->target, tok->text) ? 1 : 0;
    }
}

static void on_item_key(list_walk *walk, core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("id"))) walk->expect = LIST_EXPECT_ID;
    else if (core_str_eq(key, core_str_from_cstr("caption"))) walk->expect = LIST_EXPECT_CAPTION;
    else if (core_str_eq(key, core_str_from_cstr("timestamp"))) walk->expect = LIST_EXPECT_TIME;
    else if (core_str_eq(key, core_str_from_cstr("permalink"))) walk->expect = LIST_EXPECT_LINK;
}

static void on_list_key(list_walk *walk, const jpull_tok_t *tok) {
    if (tok->overlong) { walk->expect = LIST_EXPECT_NONE; return; }
    if (walk->depth == 1) {
        if (core_str_eq(tok->text, core_str_from_cstr("error"))) { walk->has_error = 1; return; }
        if (!core_str_eq(tok->text, core_str_from_cstr("data"))) return;
        if (walk->seen_data != 0) { walk->dest->malformed = true; return; }
        walk->seen_data = 1;
        walk->expect = LIST_EXPECT_DATA;
        return;
    }
    if (walk->in_item != 0 && walk->depth == 3) on_item_key(walk, tok->text);
}

static void on_list_open(list_walk *walk, jpull_kind_t kind) {
    walk->depth++;
    if (kind == JP_BEGIN_ARR && walk->expect == LIST_EXPECT_DATA && walk->depth == 2) {
        walk->in_data = 1;
        walk->expect = LIST_EXPECT_NONE;
        return;
    }
    if (kind == JP_BEGIN_OBJ && walk->in_data != 0 && walk->depth == 3) {
        walk->in_item = 1;
        memset(&walk->item, 0, sizeof walk->item);
        walk->expect = LIST_EXPECT_NONE;
        return;
    }
    if (walk->expect == LIST_EXPECT_DATA) walk->dest->malformed = true;
    else if (walk->expect != LIST_EXPECT_NONE) walk->item.bad_field = 1;
    walk->expect = LIST_EXPECT_NONE;
}

static void on_list_close(list_walk *walk, jpull_kind_t kind) {
    if (kind == JP_END_OBJ && walk->in_item != 0 && walk->depth == 3) {
        finish_item(walk);
        walk->in_item = 0;
    } else if (kind == JP_END_ARR && walk->in_data != 0 && walk->depth == 2) {
        walk->in_data = 0;
    }
    if (walk->depth > 0) walk->depth--;
    walk->expect = LIST_EXPECT_NONE;
}

static void on_list_value(list_walk *walk, const jpull_tok_t *tok) {
    bool in_row = walk->in_item != 0 && walk->depth == 3;
    if (tok->kind == JP_STRING && in_row && walk->expect != LIST_EXPECT_NONE) {
        store_item_str(walk, tok);
    } else if (walk->expect == LIST_EXPECT_DATA) {
        walk->dest->malformed = true;
    } else if (walk->expect != LIST_EXPECT_NONE) {
        walk->item.bad_field = 1;
    }
}

static void on_list_tok(list_walk *walk, const jpull_tok_t *tok) {
    jpull_kind_t kind = tok->kind;
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) { on_list_open(walk, kind); return; }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) { on_list_close(walk, kind); return; }
    if (kind == JP_KEY) { on_list_key(walk, tok); return; }
    if (walk->in_data != 0 && walk->depth == 2) { walk->dest->malformed = true; return; }
    on_list_value(walk, tok);
    walk->expect = LIST_EXPECT_NONE;
}

static void run_list_walk(core_str_t body, instagram_parse_work *work, list_walk *walk) {
    jpull_t pull;
    jpull_tok_t tok;
    jpull_limits_t limits = {.max_depth = 16, .max_string = INSTAGRAM_PARSE_TOK_CAP, .skip_overlong = true};
    if (!jpull_init(&pull, work->tok_room, sizeof work->tok_room, &limits)) { walk->dest->malformed = true; return; }
    if (!jpull_feed(&pull, body, true)) { walk->dest->malformed = true; return; }
    if (jpull_next(&pull, &tok) != JP_BEGIN_OBJ) { walk->dest->malformed = true; return; }
    on_list_tok(walk, &tok);
    while (jpull_next(&pull, &tok) != JP_END) {
        if (tok.kind == JP_ERROR || tok.kind == JP_NEED_MORE) { walk->dest->malformed = true; return; }
        on_list_tok(walk, &tok);
        if (walk->dest->malformed || walk->has_error != 0) return;
    }
}

static uint8_t list_verdict_of(const list_walk *walk) {
    if (walk->found != 0 && (walk->is_doubtful == 0 || walk->is_own != 0)) return CHANNELS_CHECK_PRESENT;
    if (walk->found != 0 || walk->had_unsure != 0 || walk->rows >= LIST_ROWS_ASKED) return CHANNELS_CHECK_UNSURE;
    return CHANNELS_CHECK_ABSENT;
}

static void settle_list(const list_walk *walk, instagram_list_verdict *dest) {
    dest->verdict = list_verdict_of(walk);
    if (dest->verdict == CHANNELS_CHECK_PRESENT) return;
    dest->remote_bytes = 0;
    dest->permalink_bytes = 0;
}

static bool target_is_known(const instagram_check_target *target) {
    return target != NULL && target->has_target != 0 && (target->prefix_bytes != 0 || target->by_name != 0);
}

void instagram_parse_list_body(core_str_t body, const instagram_check_target *target,
                               instagram_parse_work *work, instagram_list_verdict *dest) {
    list_walk *walk;
    memset(dest, 0, sizeof *dest);
    if (body.len == 0 || body.ptr == NULL || work == NULL) { dest->malformed = true; return; }
    if (!target_is_known(target)) {
        dest->verdict = CHANNELS_CHECK_UNSURE;
        return;
    }
    walk = &work->list_walk;
    memset(walk, 0, sizeof *walk);
    walk->target = target;
    walk->dest = dest;
    walk->look = work->look;
    run_list_walk(body, work, walk);
    if (walk->dest->malformed || walk->seen_data == 0 || walk->has_error != 0) { dest->malformed = true; return; }
    settle_list(walk, dest);
}
