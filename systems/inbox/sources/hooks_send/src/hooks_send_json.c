#include <string.h>

#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

enum {
    HOOKS_SEND_CTX_ROOT = 1,
    HOOKS_SEND_CTX_ERROR = 2,
    HOOKS_SEND_CTX_SKIP = 3,
    HOOKS_SEND_KEY_NONE = 0,
    HOOKS_SEND_KEY_ID = 1,
    HOOKS_SEND_KEY_ERROR = 2,
    HOOKS_SEND_KEY_CODE = 3,
    HOOKS_SEND_KEY_MESSAGE_ID = 4
};

typedef struct hooks_send_scan {
    hooks_send_json_doc *doc;
    uint8_t ctx[HOOKS_SEND_JSON_DEPTH];
    uint8_t pending_key;
    uint8_t reserved;
    uint16_t depth;
} hooks_send_scan;

static bool hooks_send_key_eq(core_str_t slice, const char *literal) {
    size_t len = strlen(literal);
    return slice.ptr != NULL && slice.len == len && memcmp(slice.ptr, literal, len) == 0;
}

static bool hooks_send_parse_u32(core_str_t text, uint32_t *value) {
    uint32_t acc = 0U;
    if (text.ptr == NULL || text.len == 0U || text.len > 10U) return false;
    for (size_t pos = 0U; pos < text.len; pos++) {
        unsigned char sym = (unsigned char)text.ptr[pos];
        uint32_t digit;
        if (sym < (unsigned char)'0' || sym > (unsigned char)'9') return false;
        digit = (uint32_t)(sym - (unsigned char)'0');
        if (acc > (UINT32_MAX - digit) / 10U) return false;
        acc = acc * 10U + digit;
    }
    *value = acc;
    return true;
}

static uint8_t hooks_send_key_of(uint8_t context, core_str_t key) {
    if (context == HOOKS_SEND_CTX_ROOT) {
        if (hooks_send_key_eq(key, "id")) return HOOKS_SEND_KEY_ID;
        if (hooks_send_key_eq(key, "message_id")) return HOOKS_SEND_KEY_MESSAGE_ID;
        if (hooks_send_key_eq(key, "error")) return HOOKS_SEND_KEY_ERROR;
        return HOOKS_SEND_KEY_NONE;
    }
    if (context == HOOKS_SEND_CTX_ERROR && hooks_send_key_eq(key, "code")) return HOOKS_SEND_KEY_CODE;
    return HOOKS_SEND_KEY_NONE;
}

static bool hooks_send_size_to_u32(size_t value, uint32_t limit, uint32_t *out_value) {
    if (out_value == NULL || value > (size_t)limit) return false;
    memcpy(out_value, &value, sizeof *out_value);
    return true;
}

static void hooks_send_store_id(hooks_send_json_doc *doc, const jpull_tok_t *tok) {
    uint32_t text_len = 0U;
    if (tok->kind != JP_STRING || tok->overlong || doc->id_state != 0U || tok->text.ptr == NULL) {
        doc->malformed = 1U;
        return;
    }
    if (!hooks_send_size_to_u32(tok->text.len, HOOKS_SEND_ID_MAX_BYTES, &text_len) ||
        !hooks_send_segment_ok(tok->text.ptr, text_len)) {
        doc->malformed = 1U;
        return;
    }
    doc->id_state = 1U;
    doc->id_len = text_len;
    memcpy(doc->reply_id_text, tok->text.ptr, text_len);
}

static void hooks_send_store_message_id(hooks_send_json_doc *doc, const jpull_tok_t *tok) {
    uint32_t text_len = 0U;
    if (tok->kind != JP_STRING || tok->overlong || doc->message_id_state != 0U || tok->text.ptr == NULL) {
        doc->malformed = 1U;
        return;
    }
    if (!hooks_send_size_to_u32(tok->text.len, HOOKS_SEND_ID_MAX_BYTES, &text_len) ||
        !hooks_send_segment_ok(tok->text.ptr, text_len)) {
        doc->malformed = 1U;
        return;
    }
    doc->message_id_state = 1U;
    doc->message_id_len = text_len;
    memcpy(doc->message_id_text, tok->text.ptr, text_len);
}

static void hooks_send_store_code(hooks_send_json_doc *doc, const jpull_tok_t *tok) {
    uint32_t value = 0U;
    if (tok->kind != JP_NUMBER || tok->overlong || doc->has_error_code != 0U ||
        !hooks_send_parse_u32(tok->text, &value) || value > HOOKS_SEND_ERROR_CODE_MAX) {
        doc->malformed = 1U;
        return;
    }
    doc->has_error_code = 1U;
    doc->error_code = value;
}

static void hooks_send_scalar(hooks_send_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending_key;
    scan->pending_key = HOOKS_SEND_KEY_NONE;
    if (scan->depth == 0U) {
        scan->doc->malformed = 1U;
        return;
    }
    if (key == HOOKS_SEND_KEY_ID) hooks_send_store_id(scan->doc, tok);
    else if (key == HOOKS_SEND_KEY_MESSAGE_ID) hooks_send_store_message_id(scan->doc, tok);
    else if (key == HOOKS_SEND_KEY_CODE) hooks_send_store_code(scan->doc, tok);
    else if (key == HOOKS_SEND_KEY_ERROR) scan->doc->malformed = 1U;
}

static uint8_t hooks_send_obj_ctx(hooks_send_scan *scan, uint8_t key) {
    if (scan->depth == 0U) {
        if (scan->doc->saw_root != 0U) scan->doc->malformed = 1U;
        scan->doc->saw_root = 1U;
        return HOOKS_SEND_CTX_ROOT;
    }
    if (scan->ctx[scan->depth] == HOOKS_SEND_CTX_ROOT && key == HOOKS_SEND_KEY_ERROR) {
        if (scan->doc->has_error != 0U) scan->doc->malformed = 1U;
        scan->doc->has_error = 1U;
        return HOOKS_SEND_CTX_ERROR;
    }
    if (key == HOOKS_SEND_KEY_ID || key == HOOKS_SEND_KEY_MESSAGE_ID ||
        key == HOOKS_SEND_KEY_CODE) scan->doc->malformed = 1U;
    return HOOKS_SEND_CTX_SKIP;
}

static void hooks_send_begin_obj(hooks_send_scan *scan) {
    uint8_t key = scan->pending_key;
    uint8_t next_ctx = hooks_send_obj_ctx(scan, key);
    scan->pending_key = HOOKS_SEND_KEY_NONE;
    if (scan->doc->malformed != 0U) return;
    if (scan->depth + 1U >= HOOKS_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = next_ctx;
}

static void hooks_send_begin_arr(hooks_send_scan *scan) {
    uint8_t key = scan->pending_key;
    scan->pending_key = HOOKS_SEND_KEY_NONE;
    if (scan->depth == 0U) {
        scan->doc->malformed = 1U;
        return;
    }
    if (key == HOOKS_SEND_KEY_ID || key == HOOKS_SEND_KEY_MESSAGE_ID ||
        key == HOOKS_SEND_KEY_ERROR || key == HOOKS_SEND_KEY_CODE) {
        scan->doc->malformed = 1U;
        return;
    }
    if (scan->depth + 1U >= HOOKS_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = HOOKS_SEND_CTX_SKIP;
}

static void hooks_send_token(hooks_send_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ) hooks_send_begin_obj(scan);
    else if (tok->kind == JP_BEGIN_ARR) hooks_send_begin_arr(scan);
    else if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (scan->depth == 0U) scan->doc->malformed = 1U;
        else scan->depth -= 1U;
        scan->pending_key = HOOKS_SEND_KEY_NONE;
    } else if (tok->kind == JP_KEY) {
        if (scan->depth == 0U) scan->doc->malformed = 1U;
        else scan->pending_key = tok->overlong ? HOOKS_SEND_KEY_NONE
                                               : hooks_send_key_of(scan->ctx[scan->depth], tok->text);
    } else {
        hooks_send_scalar(scan, tok);
    }
}

static bool hooks_send_drain_tokens(hooks_send_parse_work *work, hooks_send_scan *scan) {
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &work->tok);
        if (kind == JP_END) return scan->depth == 0U && scan->doc->saw_root != 0U;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        hooks_send_token(scan, &work->tok);
        if (work->doc.malformed != 0U) return false;
    }
}

bool hooks_send_parse_json(hooks_send_parse_work *work, core_str_t body) {
    jpull_limits_t limits = {JPULL_MAX_DEPTH, SIZE_MAX, true};
    hooks_send_scan scan = {.doc = &work->doc};
    memset(&work->doc, 0, sizeof work->doc);
    if (body.ptr == NULL || body.len == 0U) return false;
    if (!jpull_init(&work->pull, work->scratch, sizeof work->scratch, &limits)) return false;
    if (!jpull_feed(&work->pull, body, true)) return false;
    return hooks_send_drain_tokens(work, &scan);
}
