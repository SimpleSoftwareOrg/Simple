#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "lib/base/core/parse.h"
#include "systems/outside/d1/d1_content/src/d1_content_part.h"

static const char *const column_names[D1_CONTENT_COLS] = {
    "id", "djs", "description_en", "description_bg", "short_description_en", "short_description_bg",
    "dress_code", "dress_code_bg", "tickets", "images"};

static const char https_prefix[] = "https://";

bool d1_content_base_ok(const char *url, size_t length) {
    if (url == NULL || length < D1_CONTENT_IMAGE_BASE_MIN || length > D1_CONTENT_IMAGE_URL_MAX) return false;
    if (memcmp(url, https_prefix, sizeof https_prefix - 1u) != 0) return false;
    for (size_t index = 0; index < length; index++) {
        unsigned char letter = (unsigned char)url[index];
        if (!core_ascii_visible(letter)) return false;
    }
    return true;
}

void d1_content_base_from(const d1_image_base_set *event, ev_bytes tail, d1_content_base *base) {
    memset(base, 0, sizeof *base);
    if (event == NULL || tail.bytes == NULL || event->url_len != tail.len) return;
    if (!d1_text_all_zero(event->reserved, sizeof event->reserved)) return;
    if (!d1_content_base_ok((const char *)tail.bytes, tail.len)) return;
    memcpy(base->url, tail.bytes, tail.len);
    base->url_len = event->url_len;
}

void d1_content_start(d1_content *content, const d1_content_base *base) {
    memset(content, 0, sizeof *content);
    if (base != NULL && d1_content_base_ok(base->url, base->url_len)) content->has_base = 1u;
}

uint8_t d1_content_key(d1_content *content, core_str_t name) {
    uint8_t found = D1_CONTENT_COL_NONE;
    uint32_t mark;
    for (uint8_t index = 0; name.ptr != NULL && index < D1_CONTENT_COLS; index++) {
        if (core_str_eq(name, core_str_from_cstr(column_names[index]))) found = index;
    }
    if (found == D1_CONTENT_COL_NONE) return D1_CONTENT_COL_NONE;
    mark = 1u << found;
    if ((content->seen & mark) != 0u) content->bad |= mark;
    content->seen |= mark;
    return found;
}

bool d1_content_parse_int64(const jpull_tok_t *tok, int64_t *value) {
    return tok->kind == JP_NUMBER && !tok->overlong && jnum_to_i64(tok->text, value);
}

bool d1_content_inner_next(jpull_t *parser, jpull_tok_t *tok) {
    jpull_kind_t kind = jpull_next(parser, tok);
    return kind != JP_END && kind != JP_ERROR && kind != JP_NEED_MORE;
}

bool d1_content_array_open(d1_content *content, const jpull_tok_t *tok, bool *absent) {
    jpull_limits_t limits = {.max_depth = D1_CONTENT_INNER_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_tok_t first;
    *absent = false;
    if (tok->kind == JP_NULL || (tok->kind == JP_STRING && !tok->overlong && tok->text.len == 0u)) {
        *absent = true;
        return false;
    }
    if (tok->kind != JP_STRING || tok->overlong) return false;
    if (!jpull_init(&content->inner, content->inner_token, sizeof content->inner_token, &limits)) return false;
    if (!jpull_feed(&content->inner, tok->text, true)) return false;
    return d1_content_inner_next(&content->inner, &first) && first.kind == JP_BEGIN_ARR;
}

static void mark_bad_column(d1_content *content, uint8_t column) {
    if (column >= D1_CONTENT_COL_DJS && column <= D1_CONTENT_COL_DRESS_BG) {
        uint8_t field = column;
        field -= D1_CONTENT_COL_DJS;
        content->text_len[field] = 0;
        d1_content_mark_cut(content, field);
    } else if (column == D1_CONTENT_COL_TICKETS) {
        content->ticket_count = 0;
        content->ticket_cut = 1u;
    } else if (column == D1_CONTENT_COL_IMAGES && content->has_base != 0u) {
        content->image_count = 0;
        content->image_cut = 1u;
    }
}

static void decode_column(d1_content *content, const d1_content_base *base, uint8_t column, const jpull_tok_t *tok) {
    if (column == D1_CONTENT_COL_ID) {
        if (tok->kind != JP_STRING || tok->overlong || !d1_text_uuid(tok->text, content->ident)) {
            content->bad |= 1u << column;
        }
    } else if (column == D1_CONTENT_COL_DJS) {
        d1_content_set_djs(content, tok);
    } else if (column <= D1_CONTENT_COL_DRESS_BG) {
        uint8_t field = column;
        field -= D1_CONTENT_COL_DJS;
        d1_content_set_text_field(content, field, tok);
    } else if (column == D1_CONTENT_COL_TICKETS) {
        d1_content_parse_tickets(content, tok);
    } else {
        d1_content_parse_images(content, base, tok);
    }
}

void d1_content_value(d1_content *content, const d1_content_base *base, uint8_t column, const jpull_tok_t *tok) {
    if (column >= D1_CONTENT_COLS) return;
    if ((content->bad & (1u << column)) != 0u) {
        mark_bad_column(content, column);
        return;
    }
    decode_column(content, base, column, tok);
}

static bool ticket_after(const d1_content *content, uint8_t left, uint8_t right) {
    if (content->ticket_has_order[left] != content->ticket_has_order[right]) {
        return content->ticket_has_order[left] < content->ticket_has_order[right];
    }
    return content->ticket_has_order[left] != 0u && content->ticket_order[left] > content->ticket_order[right];
}

void d1_content_sort_tickets(d1_content *content) {
    for (uint8_t index = 1; index < content->ticket_count; index++) {
        d1_content_ticket_row row = content->tickets[index];
        int64_t order = content->ticket_order[index];
        uint8_t has_order = content->ticket_has_order[index];
        uint8_t place = index;
        while (place > 0u) {
            uint8_t prev = place;
            prev--;
            if (!ticket_after(content, prev, place)) break;
            content->tickets[place] = content->tickets[prev];
            content->ticket_order[place] = content->ticket_order[prev];
            content->ticket_has_order[place] = content->ticket_has_order[prev];
            content->tickets[prev] = row;
            content->ticket_order[prev] = order;
            content->ticket_has_order[prev] = has_order;
            place = prev;
        }
    }
}

void d1_content_sort_images(d1_content *content) {
    for (uint8_t index = 1; index < content->image_count; index++) {
        d1_content_image_row row = content->images[index];
        uint8_t place = index;
        while (place > 0u) {
            uint8_t prev = place;
            prev--;
            if (content->images[prev].order <= row.order) break;
            content->images[place] = content->images[prev];
            place = prev;
        }
        content->images[place] = row;
    }
}

bool d1_content_row_ok(const d1_content *content) {
    uint32_t mark = 1u << D1_CONTENT_COL_ID;
    return (content->seen & mark) != 0u && (content->bad & mark) == 0u;
}

void d1_content_finish(d1_content *content) {
    d1_content_sort_tickets(content);
    d1_content_sort_images(content);
}

uint32_t d1_content_pack_texts(const d1_content *content, d1_content_texts_put *put,
                               char tail[D1_CONTENT_TAIL_MAX]) {
    uint16_t *fields[D1_CONTENT_TEXTS] = {
        &put->djs_bytes, &put->description_en_bytes, &put->description_bg_bytes,
        &put->short_description_en_bytes, &put->short_description_bg_bytes,
        &put->dress_code_bytes, &put->dress_code_bg_bytes};
    uint32_t used = 0;
    memset(put, 0, sizeof *put);
    memcpy(put->event_id, content->ident, D1_ID_BYTES);
    put->cut_fields = content->cut_fields;
    for (uint8_t index = 0; index < D1_CONTENT_TEXTS; index++) {
        uint16_t len = content->text_len[index];
        *fields[index] = len;
        if (len > 0u) memcpy(tail + used, content->text + d1_content_text_offset(index), len);
        used += len;
    }
    return used;
}

uint32_t d1_content_pack_tickets(const d1_content *content, d1_content_tickets_put *put,
                                 char tail[D1_CONTENT_TICKETS_TAIL_MAX]) {
    uint32_t bytes = (uint32_t)content->ticket_count * D1_CONTENT_TICKET_ROW_BYTES;
    memset(put, 0, sizeof *put);
    memcpy(put->event_id, content->ident, D1_ID_BYTES);
    put->count = content->ticket_count;
    put->cut = content->ticket_cut;
    if (bytes > 0u) memcpy(tail, content->tickets, bytes);
    return bytes;
}

uint32_t d1_content_pack_images(const d1_content *content, d1_content_images_put *put,
                                char tail[D1_CONTENT_IMAGES_TAIL_MAX]) {
    uint32_t bytes = (uint32_t)content->image_count * D1_CONTENT_IMAGE_ROW_BYTES;
    memset(put, 0, sizeof *put);
    memcpy(put->event_id, content->ident, D1_ID_BYTES);
    put->count = content->image_count;
    put->cut = content->image_cut;
    if (bytes > 0u) memcpy(tail, content->images, bytes);
    return bytes;
}
