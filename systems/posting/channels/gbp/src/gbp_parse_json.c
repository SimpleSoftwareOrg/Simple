#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

bool gbp_json_open(gbp_parse_work *work, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = 16;
    limits.skip_overlong = true;
    if (body.ptr == NULL && body.len > 0) return false;
    if (!jpull_init(&work->parser, work->json_room, sizeof work->json_room, &limits)) return false;
    return jpull_feed(&work->parser, body, true);
}

bool gbp_json_expect_end(jpull_t *parser) {
    jpull_tok_t tok;
    return jpull_next(parser, &tok) == JP_END;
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
        if (*depth >= 16) return false;
        *depth += 1;
    } else if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        *depth -= 1;
    }
    return true;
}

bool gbp_json_skip_value(jpull_t *parser, jpull_kind_t first) {
    uint32_t depth = 1;
    jpull_tok_t tok;
    if (is_skip_error(first)) return false;
    if (!is_container_open(first)) return true;
    while (depth > 0) {
        if (!step_skip_depth(jpull_next(parser, &tok), &depth)) return false;
    }
    return true;
}

bool gbp_json_copy_capped(core_str_t src, char *dst, size_t cap, uint32_t *out_len) {
    if (src.len > cap || src.len > UINT32_MAX) return false;
    if (src.len > 0) memcpy(dst, src.ptr, src.len);
    memcpy(out_len, &src.len, sizeof *out_len);
    return true;
}

uint8_t gbp_json_state_of(core_str_t text) {
    if (core_str_eq(text, core_str_from_cstr("LIVE"))) return GBP_POST_LIVE;
    if (core_str_eq(text, core_str_from_cstr("PROCESSING"))) return GBP_POST_PROCESSING;
    if (core_str_eq(text, core_str_from_cstr("REJECTED"))) return GBP_POST_REJECTED;
    return GBP_POST_NONE;
}

static bool read_post_event(jpull_t *parser, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (kind != JP_BEGIN_OBJ) return false;
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        bool is_title = !tok.overlong && core_str_eq(tok.text, core_str_from_cstr("title"));
        kind = jpull_next(parser, &tok);
        if (!is_title) {
            if (!gbp_json_skip_value(parser, kind)) return false;
            continue;
        }
        if (post->seen_title != 0 || kind != JP_STRING || tok.overlong) return false;
        if (!gbp_json_copy_capped(tok.text, post->title, sizeof post->title, &post->title_bytes)) return false;
        post->seen_title = 1;
    }
    return kind == JP_END_OBJ;
}

static bool take_post_string(const jpull_tok_t *tok, char *dst, size_t cap, uint32_t *out_len) {
    if (tok->kind != JP_STRING || tok->overlong) return false;
    return gbp_json_copy_capped(tok->text, dst, cap, out_len);
}

static bool handle_post_field_text(const char *key_buf, size_t key_len, const jpull_tok_t *tok,
                                   gbp_post_fields *post) {
    core_str_t key = {key_buf, key_len};
    if (core_str_eq(key, core_str_from_cstr("name"))) {
        if (post->seen_name != 0) return false;
        post->seen_name = 1;
        return take_post_string(tok, post->name, sizeof post->name, &post->name_bytes);
    }
    if (core_str_eq(key, core_str_from_cstr("state"))) {
        if (post->seen_state != 0 || tok->kind != JP_STRING || tok->overlong) return false;
        post->seen_state = 1;
        post->post_state = gbp_json_state_of(tok->text);
        return post->post_state != GBP_POST_NONE;
    }
    return false;
}

static bool handle_post_meta(const char *key_buf, size_t key_len, const jpull_tok_t *tok, gbp_post_fields *post) {
    core_str_t key = {key_buf, key_len};
    if (core_str_eq(key, core_str_from_cstr("searchUrl"))) {
        if (post->seen_url != 0) return false;
        post->seen_url = 1;
        return take_post_string(tok, post->search_url, sizeof post->search_url, &post->url_bytes);
    }
    if (core_str_eq(key, core_str_from_cstr("createTime"))) {
        if (post->seen_create != 0 || tok->kind != JP_STRING || tok->overlong) return false;
        post->seen_create = 1;
        if (!gbp_json_copy_capped(tok->text, post->create_text, sizeof post->create_text, &post->create_bytes)) {
            return false;
        }
        post->create_valid = gbp_parse_rfc3339_utc(tok->text, &post->create_utc) ? 1u : 0u;
        return true;
    }
    return false;
}

static bool dispatch_post_key(jpull_t *parser, const char *key_buf, size_t key_len, gbp_post_fields *post) {
    core_str_t key = {key_buf, key_len};
    jpull_tok_t tok;
    jpull_kind_t kind;
    if (core_str_eq(key, core_str_from_cstr("event"))) return read_post_event(parser, post);
    kind = jpull_next(parser, &tok);
    if (core_str_eq(key, core_str_from_cstr("name")) || core_str_eq(key, core_str_from_cstr("state"))) {
        return handle_post_field_text(key_buf, key_len, &tok, post);
    }
    if (core_str_eq(key, core_str_from_cstr("searchUrl")) || core_str_eq(key, core_str_from_cstr("createTime"))) {
        return handle_post_meta(key_buf, key_len, &tok, post);
    }
    return gbp_json_skip_value(parser, kind);
}

bool gbp_json_parse_post_object(jpull_t *parser, gbp_post_fields *post) {
    char key_buf[GBP_KEY_BUF_BYTES];
    jpull_tok_t tok;
    jpull_kind_t kind;
    memset(post, 0, sizeof *post);
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        if (!tok.overlong && tok.text.len <= sizeof key_buf) {
            memcpy(key_buf, tok.text.ptr, tok.text.len);
            if (!dispatch_post_key(parser, key_buf, tok.text.len, post)) return false;
            continue;
        }
        kind = jpull_next(parser, &tok);
        if (!gbp_json_skip_value(parser, kind)) return false;
    }
    return kind == JP_END_OBJ;
}

bool gbp_json_parse_post(gbp_parse_work *work, core_str_t body) {
    jpull_tok_t tok;
    if (!gbp_json_open(work, body)) return false;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return false;
    if (!gbp_json_parse_post_object(&work->parser, &work->post)) return false;
    return gbp_json_expect_end(&work->parser);
}

bool gbp_json_parse_empty_object(gbp_parse_work *work, core_str_t body) {
    jpull_tok_t tok;
    if (!gbp_json_open(work, body)) return false;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return false;
    if (jpull_next(&work->parser, &tok) != JP_END_OBJ) return false;
    return gbp_json_expect_end(&work->parser);
}
