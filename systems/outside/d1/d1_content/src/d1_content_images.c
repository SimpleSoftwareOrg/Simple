#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/outside/d1/d1_content/src/d1_content_part.h"

enum { IMAGE_KEY_NONE = 0, IMAGE_KEY_PATH, IMAGE_KEY_VARIANT, IMAGE_KEY_ORDER };

static uint8_t image_member(core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("storage_path"))) return IMAGE_KEY_PATH;
    if (core_str_eq(key, core_str_from_cstr("variant"))) return IMAGE_KEY_VARIANT;
    if (core_str_eq(key, core_str_from_cstr("sort_order"))) return IMAGE_KEY_ORDER;
    return IMAGE_KEY_NONE;
}

static bool variant_ok(core_str_t text) {
    if (text.len < 1u || text.len > D1_CONTENT_IMAGE_VARIANT_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char letter = (unsigned char)text.ptr[index];
        bool allowed = (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-';
        if (!allowed) return false;
    }
    return true;
}

static bool path_ok(core_str_t text) {
    if (text.len < 1u || text.len > D1_CONTENT_IMAGE_URL_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char letter = (unsigned char)text.ptr[index];
        if (!core_ascii_visible(letter)) return false;
    }
    return true;
}

static void image_path(d1_image_draft *draft, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING || tok->overlong || !path_ok(tok->text)) {
        draft->bad = true;
        return;
    }
    memcpy(draft->path_room, tok->text.ptr, tok->text.len);
    if (tok->text.len <= D1_CONTENT_IMAGE_URL_MAX) draft->path_len = d1_content_u16(tok->text.len);
    draft->has_path = true;
}

static void image_variant(d1_image_draft *draft, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING || tok->overlong || !variant_ok(tok->text)) {
        draft->bad = true;
        return;
    }
    memcpy(draft->row.variant, tok->text.ptr, tok->text.len);
    if (tok->text.len <= D1_CONTENT_IMAGE_VARIANT_MAX) draft->row.var_len = d1_content_u8(tok->text.len);
    draft->has_variant = true;
}

static void image_order(d1_image_draft *draft, const jpull_tok_t *tok) {
    int64_t order = 0;
    if (tok->kind == JP_NULL) return;
    if (!d1_content_parse_int64(tok, &order) || order < 0 || order > UINT16_MAX) {
        draft->bad = true;
        return;
    }
    if (order >= 0 && order <= UINT16_MAX) draft->row.order = d1_content_u16((uint64_t)order);
    draft->has_order = true;
}

static void image_field(d1_image_draft *draft, const jpull_tok_t *tok) {
    if (draft->member == IMAGE_KEY_PATH) image_path(draft, tok);
    else if (draft->member == IMAGE_KEY_VARIANT) image_variant(draft, tok);
    else if (draft->member == IMAGE_KEY_ORDER) image_order(draft, tok);
}

static void skip_nested_image(jpull_t *parser, jpull_kind_t first) {
    uint32_t depth = 1;
    jpull_tok_t tok;
    if (first != JP_BEGIN_OBJ && first != JP_BEGIN_ARR) return;
    while (depth > 0u) {
        if (!d1_content_inner_next(parser, &tok)) return;
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) depth++;
        if (tok.kind == JP_END_OBJ || tok.kind == JP_END_ARR) depth--;
    }
}

static bool read_image_object(jpull_t *parser, d1_image_draft *draft, uint16_t index) {
    jpull_tok_t tok;
    memset(draft, 0, sizeof *draft);
    draft->index = index;
    while (d1_content_inner_next(parser, &tok)) {
        if (tok.kind == JP_END_OBJ) return true;
        if (tok.kind == JP_KEY) {
            draft->member = tok.overlong ? IMAGE_KEY_NONE : image_member(tok.text);
            continue;
        }
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) {
            draft->bad = true;
            skip_nested_image(parser, tok.kind);
        } else {
            image_field(draft, &tok);
        }
        draft->member = IMAGE_KEY_NONE;
    }
    return false;
}

static void commit_image(d1_content *content, const d1_content_base *base, d1_image_draft *draft) {
    uint32_t total = (uint32_t)base->url_len + draft->path_len;
    if (draft->bad || !draft->has_path || !draft->has_variant || total > D1_CONTENT_IMAGE_URL_MAX) {
        content->image_cut = 1u;
        return;
    }
    memcpy(draft->row.url, base->url, base->url_len);
    memcpy(draft->row.url + base->url_len, draft->path_room, draft->path_len);
    if (total <= D1_CONTENT_IMAGE_URL_MAX) draft->row.url_len = d1_content_u16(total);
    if (!d1_content_base_ok(draft->row.url, draft->row.url_len) || content->image_count >= D1_CONTENT_IMAGES_MAX) {
        content->image_cut = 1u;
        return;
    }
    if (!draft->has_order) draft->row.order = draft->index;
    content->images[content->image_count] = draft->row;
    content->image_count++;
}

static bool image_element(d1_content *content, const d1_content_base *base, const jpull_tok_t *item, uint16_t index) {
    d1_image_draft *draft = &content->image_draft;
    if (item->kind != JP_BEGIN_OBJ) {
        content->image_cut = 1u;
        skip_nested_image(&content->inner, item->kind);
        return true;
    }
    if (!read_image_object(&content->inner, draft, index)) return false;
    commit_image(content, base, draft);
    return true;
}

void d1_content_parse_images(d1_content *content, const d1_content_base *base, const jpull_tok_t *tok) {
    bool absent = false;
    jpull_tok_t item;
    uint16_t index = 0;
    if (content->has_base == 0u || base == NULL) return;
    if (!d1_content_array_open(content, tok, &absent)) {
        if (!absent) content->image_cut = 1u;
        return;
    }
    while (d1_content_inner_next(&content->inner, &item)) {
        if (item.kind == JP_END_ARR) return;
        if (!image_element(content, base, &item, index)) {
            content->image_cut = 1u;
            return;
        }
        index++;
    }
    content->image_cut = 1u;
}
