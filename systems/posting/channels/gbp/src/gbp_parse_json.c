#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

bool gbp_json_open(gbp_parse_work *work, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default(); limits.max_depth = GBP_JSON_DEPTH_MAX;
    limits.skip_overlong = true; if (body.ptr == NULL && body.len > 0) return false;
    if (!jpull_init(&work->parser, work->json_room, sizeof work->json_room, &limits)) return false; return jpull_feed(&work->parser, body, true);
}

bool gbp_json_expect_end(jpull_t *parser) {
    jpull_tok_t tok; return jpull_next(parser, &tok) == JP_END;
}

static bool is_skip_error(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_NEED_MORE || kind == JP_END;
}

static bool is_container_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool step_skip_depth(jpull_kind_t kind, uint32_t *depth) {
    if (is_skip_error(kind)) return false;
    if (is_container_open(kind)) {
        if (*depth >= GBP_JSON_DEPTH_MAX) return false;
        *depth += 1;
    } else if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        *depth -= 1;
    }
    return true;
}

bool gbp_json_skip_value(jpull_t *parser, jpull_kind_t first) {
    uint32_t depth = 1; jpull_tok_t tok;
    if (is_skip_error(first)) return false; if (!is_container_open(first)) return true;
    while (depth > 0) {
        if (!step_skip_depth(jpull_next(parser, &tok), &depth)) return false;
    }
    return true;
}

bool gbp_json_copy_capped(core_str_t src, char *dst, size_t cap, uint32_t *out_len) {
    if (src.len > cap || src.len > UINT32_MAX) return false; if (src.len > 0) memcpy(dst, src.ptr, src.len);
    memcpy(out_len, &src.len, sizeof *out_len); return true;
}

static uint8_t state_of(core_str_t text) {
    if (core_str_eq(text, core_str_from_cstr("LIVE"))) return GBP_POST_LIVE;
    if (core_str_eq(text, core_str_from_cstr("RECURRING"))) return GBP_POST_LIVE;
    if (core_str_eq(text, core_str_from_cstr("PROCESSING"))) return GBP_POST_PROCESSING;
    if (core_str_eq(text, core_str_from_cstr("SCHEDULED"))) return GBP_POST_PROCESSING;
    if (core_str_eq(text, core_str_from_cstr("REJECTED"))) return GBP_POST_REJECTED;
    return GBP_POST_OTHER;
}

bool gbp_json_read_text(jpull_t *parser, const gbp_text_slot *slot, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    bool fits = *slot->seen == 0 && kind == JP_STRING && !tok.overlong;
    if (!fits || !gbp_json_copy_capped(tok.text, slot->room, slot->cap, slot->length)) post->bad_shape = 1;
    *slot->seen = 1;
    return gbp_json_skip_value(parser, kind);
}

static bool read_state(jpull_t *parser, gbp_post_fields *post) {
    char room[GBP_STATUS_BUF_BYTES];
    uint32_t length = 0;
    gbp_text_slot slot = {room, sizeof room, &length, &post->seen_state};
    if (!gbp_json_read_text(parser, &slot, post)) return false;
    post->post_state = state_of((core_str_t){room, length});
    return true;
}

static bool read_create_time(jpull_t *parser, gbp_post_fields *post) {
    gbp_text_slot slot = {post->create_text, sizeof post->create_text, &post->create_bytes, &post->seen_create};
    core_str_t text;
    if (!gbp_json_read_text(parser, &slot, post)) return false;
    text = (core_str_t){post->create_text, post->create_bytes};
    post->create_valid = gbp_parse_rfc3339_utc(text, &post->create_utc) ? 1u : 0u;
    return true;
}

static bool read_post_member(jpull_t *parser, core_str_t key, gbp_post_fields *post) {
    gbp_text_slot name = {post->name, sizeof post->name, &post->name_bytes, &post->seen_name};
    gbp_text_slot url = {post->search_url, sizeof post->search_url, &post->url_bytes, &post->seen_url};
    jpull_tok_t tok;
    if (core_str_eq(key, core_str_from_cstr("name"))) return gbp_json_read_text(parser, &name, post);
    if (core_str_eq(key, core_str_from_cstr("searchUrl"))) return gbp_json_read_text(parser, &url, post);
    if (core_str_eq(key, core_str_from_cstr("state"))) return read_state(parser, post);
    if (core_str_eq(key, core_str_from_cstr("createTime"))) return read_create_time(parser, post);
    if (core_str_eq(key, core_str_from_cstr("event"))) return gbp_json_read_event(parser, post);
    return gbp_json_skip_value(parser, jpull_next(parser, &tok));
}

bool gbp_json_parse_post_object(jpull_t *parser, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind;
    memset(post, 0, sizeof *post);
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        core_str_t key = tok.overlong ? core_str_from_cstr("") : tok.text;
        if (!read_post_member(parser, key, post)) return false;
    }
    return kind == JP_END_OBJ;
}

bool gbp_json_parse_post(gbp_parse_work *work, core_str_t body) {
    jpull_tok_t tok;
    if (!gbp_json_open(work, body)) return false;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return false;
    if (!gbp_json_parse_post_object(&work->parser, &work->post)) return false;
    return work->post.bad_shape == 0 && gbp_json_expect_end(&work->parser);
}

bool gbp_json_parse_empty_object(gbp_parse_work *work, core_str_t body) {
    jpull_tok_t tok; if (!gbp_json_open(work, body)) return false;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return false; if (jpull_next(&work->parser, &tok) != JP_END_OBJ) return false;
    return gbp_json_expect_end(&work->parser);
}
