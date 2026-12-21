#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/outside/d1/d1_content/src/d1_content_part.h"

enum {
    TICKET_KEY_NONE = 0,
    TICKET_KEY_NAME,
    TICKET_KEY_NAME_EN,
    TICKET_KEY_NAME_BG,
    TICKET_KEY_PRICE,
    TICKET_KEY_SORT_ORDER,
    TICKET_KEY_PER_PERSON
};

static uint8_t ticket_member(core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("name"))) return TICKET_KEY_NAME;
    if (core_str_eq(key, core_str_from_cstr("name_en"))) return TICKET_KEY_NAME_EN;
    if (core_str_eq(key, core_str_from_cstr("name_bg"))) return TICKET_KEY_NAME_BG;
    if (core_str_eq(key, core_str_from_cstr("price"))) return TICKET_KEY_PRICE;
    if (core_str_eq(key, core_str_from_cstr("sort_order"))) return TICKET_KEY_SORT_ORDER;
    if (core_str_eq(key, core_str_from_cstr("per_person"))) return TICKET_KEY_PER_PERSON;
    return TICKET_KEY_NONE;
}

static bool token_text_valid(const jpull_tok_t *tok) {
    return tok->kind == JP_STRING && !tok->overlong && d1_content_utf8_no_nul(tok->text.ptr, tok->text.len);
}

static void ticket_name(d1_ticket_draft *draft, const jpull_tok_t *tok, bool bulgarian) {
    char *dest = bulgarian ? draft->row.name_bg : draft->row.name_en;
    uint8_t limit = bulgarian ? D1_CONTENT_TICKET_NAME_BG_MAX : D1_CONTENT_TICKET_NAME_EN_MAX;
    uint8_t *length = bulgarian ? &draft->row.bg_len : &draft->row.en_len;
    if (tok->kind == JP_NULL) return;
    memset(dest, 0, limit);
    *length = 0;
    if (!token_text_valid(tok)) {
        draft->bad = true;
        return;
    }
    if (!d1_content_copy_name(tok, dest, limit, length)) draft->cut = true;
    if (!bulgarian && tok->text.len > 0u) draft->has_name_en = true;
}

static void ticket_fallback(d1_ticket_draft *draft, const jpull_tok_t *tok) {
    size_t kept;
    if (tok->kind == JP_NULL) return;
    if (!token_text_valid(tok)) {
        draft->bad = true;
        return;
    }
    kept = tok->text.len < sizeof draft->fallback_room ? tok->text.len : sizeof draft->fallback_room;
    if (kept > 0u) memcpy(draft->fallback_room, tok->text.ptr, kept);
    if (kept <= sizeof draft->fallback_room) draft->fallback_len = d1_content_u8(kept);
}

static void ticket_per_person(d1_ticket_draft *draft, const jpull_tok_t *tok) {
    int64_t number = 0;
    if (tok->kind == JP_NULL || tok->kind == JP_FALSE) {
        draft->row.per_couple = 1u;
    } else if (tok->kind == JP_TRUE) {
        draft->row.per_couple = 0u;
    } else if (d1_content_parse_int64(tok, &number) && (number == 0 || number == 1)) {
        draft->row.per_couple = number == 0 ? 1u : 0u;
    } else {
        draft->bad = true;
    }
}

static void ticket_order(d1_ticket_draft *draft, const jpull_tok_t *tok) {
    int64_t value = 0;
    if (tok->kind == JP_NULL) return;
    draft->has_order = d1_content_parse_int64(tok, &value);
    if (draft->has_order) draft->order = value;
    else draft->bad = true;
}

static void ticket_field(d1_ticket_draft *draft, const jpull_tok_t *tok) {
    int64_t value = 0;
    if (draft->member == TICKET_KEY_NAME) ticket_fallback(draft, tok);
    else if (draft->member == TICKET_KEY_NAME_EN) ticket_name(draft, tok, false);
    else if (draft->member == TICKET_KEY_NAME_BG) ticket_name(draft, tok, true);
    else if (draft->member == TICKET_KEY_PRICE) {
        draft->has_price = d1_content_parse_int64(tok, &value) && value >= 0;
        if (draft->has_price) draft->row.price = value;
        else draft->bad = true;
    } else if (draft->member == TICKET_KEY_SORT_ORDER) {
        ticket_order(draft, tok);
    } else if (draft->member == TICKET_KEY_PER_PERSON) {
        ticket_per_person(draft, tok);
    }
}

static void skip_nested(jpull_t *parser, jpull_kind_t first, bool *bad) {
    uint32_t depth = 1;
    jpull_tok_t tok;
    if (first != JP_BEGIN_OBJ && first != JP_BEGIN_ARR) return;
    *bad = true;
    while (depth > 0u) {
        if (!d1_content_inner_next(parser, &tok)) return;
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) depth++;
        if (tok.kind == JP_END_OBJ || tok.kind == JP_END_ARR) depth--;
    }
}

static bool read_ticket_object(jpull_t *parser, d1_ticket_draft *draft) {
    jpull_tok_t tok;
    memset(draft, 0, sizeof *draft);
    draft->row.per_couple = 1u;
    while (d1_content_inner_next(parser, &tok)) {
        if (tok.kind == JP_END_OBJ) return true;
        if (tok.kind == JP_KEY) {
            draft->member = tok.overlong ? TICKET_KEY_NONE : ticket_member(tok.text);
            continue;
        }
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) skip_nested(parser, tok.kind, &draft->bad);
        else ticket_field(draft, &tok);
        draft->member = TICKET_KEY_NONE;
    }
    return false;
}

static void apply_fallback(d1_ticket_draft *draft) {
    size_t kept;
    if (draft->has_name_en || draft->fallback_len == 0u) return;
    kept = d1_content_utf8_prefix(draft->fallback_room, draft->fallback_len, D1_CONTENT_TICKET_NAME_EN_MAX);
    if (kept < draft->fallback_len) draft->cut = true;
    if (kept > 0u) memcpy(draft->row.name_en, draft->fallback_room, kept);
    if (kept <= D1_CONTENT_TICKET_NAME_EN_MAX) draft->row.en_len = d1_content_u8(kept);
}

static void commit_ticket(d1_content *content, d1_ticket_draft *draft) {
    if (draft->bad || !draft->has_price) {
        content->ticket_cut = 1u;
        return;
    }
    apply_fallback(draft);
    if (draft->cut) content->ticket_cut = 1u;
    if (content->ticket_count >= D1_CONTENT_TICKETS_MAX) {
        content->ticket_cut = 1u;
        return;
    }
    content->tickets[content->ticket_count] = draft->row;
    content->ticket_order[content->ticket_count] = draft->order;
    content->ticket_has_order[content->ticket_count] = draft->has_order ? 1u : 0u;
    content->ticket_count++;
}

static bool ticket_element(d1_content *content, const jpull_tok_t *item) {
    d1_ticket_draft *draft = &content->ticket_draft;
    bool ignored = false;
    if (item->kind != JP_BEGIN_OBJ) {
        content->ticket_cut = 1u;
        skip_nested(&content->inner, item->kind, &ignored);
        return true;
    }
    if (!read_ticket_object(&content->inner, draft)) return false;
    commit_ticket(content, draft);
    return true;
}

void d1_content_parse_tickets(d1_content *content, const jpull_tok_t *tok) {
    bool absent = false;
    jpull_tok_t item;
    if (!d1_content_array_open(content, tok, &absent)) {
        if (!absent) content->ticket_cut = 1u;
        return;
    }
    while (d1_content_inner_next(&content->inner, &item)) {
        if (item.kind == JP_END_ARR) return;
        if (!ticket_element(content, &item)) {
            content->ticket_cut = 1u;
            return;
        }
    }
    content->ticket_cut = 1u;
}
