#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

enum {
    CBIND_REPLY_ROOMS = 2,
    CBIND_REPLY_DEPTH_MAX = 65,
    CBIND_CTX_ROOT = 1,
    CBIND_CTX_RESULT = 2,
    CBIND_CTX_CONTENT = 3,
    CBIND_CTX_ITEM = 4,
    CBIND_CTX_SKIP = 5,
    CBIND_KEY_NONE = 0,
    CBIND_KEY_SKIP = 1,
    CBIND_KEY_RPC = 2,
    CBIND_KEY_ID = 3,
    CBIND_KEY_RESULT = 4,
    CBIND_KEY_ERROR = 5,
    CBIND_KEY_CONTENT = 6,
    CBIND_KEY_IS_ERROR = 7,
    CBIND_KEY_TYPE = 8,
    CBIND_KEY_TEXT = 9
};

typedef struct cbind_reply_key_row {
    const char *name;
    uint8_t code;
} cbind_reply_key_row;

typedef struct cbind_reply_scan {
    uint8_t ctx[CBIND_REPLY_DEPTH_MAX];
    char *text_room;
    size_t text_bytes;
    uint16_t depth;
    uint32_t seen_mask;
    uint8_t pending;
    uint8_t item_count;
    uint8_t is_error;
    uint8_t failed;
} cbind_reply_scan;

static const cbind_reply_key_row cbind_reply_root_rows[] = {
    {"jsonrpc", CBIND_KEY_RPC}, {"id", CBIND_KEY_ID}, {"result", CBIND_KEY_RESULT}, {"error", CBIND_KEY_ERROR}
};

static const cbind_reply_key_row cbind_reply_result_rows[] = {
    {"content", CBIND_KEY_CONTENT}, {"isError", CBIND_KEY_IS_ERROR}
};

static const cbind_reply_key_row cbind_reply_item_rows[] = {
    {"type", CBIND_KEY_TYPE}, {"text", CBIND_KEY_TEXT}
};

static bool cbind_reply_is_lit(core_str_t text, const char *literal) {
    size_t length = strlen(literal);
    return text.ptr != NULL && text.len == length && memcmp(text.ptr, literal, length) == 0;
}

static uint32_t cbind_reply_bit(uint8_t code) {
    return (uint32_t)1u << code;
}

static uint8_t cbind_reply_map_key(const cbind_reply_key_row *rows, size_t count, core_str_t key) {
    for (size_t index = 0u; index < count; index++) {
        size_t length = strlen(rows[index].name);
        if (key.ptr != NULL && key.len == length && memcmp(key.ptr, rows[index].name, length) == 0) {
            return rows[index].code;
        }
    }
    return CBIND_KEY_SKIP;
}

static bool cbind_reply_take_key(cbind_reply_scan *scan, uint8_t code) {
    uint32_t bit;
    if (code == CBIND_KEY_SKIP) return true;
    if (code == CBIND_KEY_ERROR && (scan->seen_mask & cbind_reply_bit(CBIND_KEY_RESULT)) != 0u) return false;
    if (code == CBIND_KEY_RESULT && (scan->seen_mask & cbind_reply_bit(CBIND_KEY_ERROR)) != 0u) return false;
    bit = cbind_reply_bit(code);
    if ((scan->seen_mask & bit) != 0u) return false;
    scan->seen_mask |= bit;
    return true;
}

static bool cbind_reply_copy_token(const jpull_tok_t *tok, char *text_room) {
    if (tok->overlong || (tok->text.len > 0u && tok->text.ptr == NULL)) return false;
    if (tok->text.len > 0u) memcpy(text_room, tok->text.ptr, tok->text.len);
    return true;
}

static bool cbind_reply_room_ok(const unsigned char *work, size_t work_bytes) {
    size_t max_text = work_bytes / CBIND_REPLY_ROOMS;
    return work != NULL && max_text >= 1u && max_text <= (size_t)WORK_CONTENT_BLOB_BYTES_MAX;
}

static size_t cbind_reply_text_limit(size_t work_bytes) {
    return (work_bytes / CBIND_REPLY_ROOMS) * (size_t)CBIND_REPLY_TEXT_FACTOR + (size_t)CBIND_REPLY_ENVELOPE_MAX;
}

static bool cbind_reply_quoted_ok(core_str_t quoted) {
    return quoted.ptr != NULL && quoted.len > 0u && quoted.len <= (size_t)CBIND_REPLY_BODY_MAX;
}

static bool cbind_reply_set_rpc(core_str_t text) {
    return cbind_reply_is_lit(text, "2.0");
}

static bool cbind_reply_set_text(cbind_reply_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING || !cbind_reply_copy_token(tok, scan->text_room)) return false;
    scan->text_bytes = tok->text.len;
    return true;
}

static bool cbind_reply_set_type(const jpull_tok_t *tok) {
    return tok->kind == JP_STRING && cbind_reply_is_lit(tok->text, "text");
}

static bool cbind_reply_set_is_error(cbind_reply_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_TRUE) scan->is_error = 1u;
    return tok->kind == JP_TRUE || tok->kind == JP_FALSE;
}

static bool cbind_reply_scalar_key(cbind_reply_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    if (key == CBIND_KEY_RPC) return tok->kind == JP_STRING && cbind_reply_set_rpc(tok->text);
    if (key == CBIND_KEY_IS_ERROR) return cbind_reply_set_is_error(scan, tok);
    if (key == CBIND_KEY_TYPE) return cbind_reply_set_type(tok);
    if (key == CBIND_KEY_TEXT) return cbind_reply_set_text(scan, tok);
    if (key == CBIND_KEY_RESULT || key == CBIND_KEY_CONTENT) return false;
    return true;
}

static bool cbind_reply_scalar(cbind_reply_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending;
    scan->pending = CBIND_KEY_NONE;
    if (key != CBIND_KEY_NONE) return cbind_reply_scalar_key(scan, key, tok);
    if (scan->ctx[scan->depth] == CBIND_CTX_CONTENT) {
        if (scan->item_count < UINT8_MAX) scan->item_count += 1u;
        return true;
    }
    return scan->ctx[scan->depth] == CBIND_CTX_SKIP;
}

static bool cbind_reply_key(cbind_reply_scan *scan, const jpull_tok_t *tok) {
    uint8_t code;
    if (scan->depth == 0u || tok->overlong) return false;
    if (scan->ctx[scan->depth] == CBIND_CTX_SKIP) {
        scan->pending = CBIND_KEY_SKIP;
        return true;
    }
    if (scan->ctx[scan->depth] == CBIND_CTX_ROOT) {
        code = cbind_reply_map_key(cbind_reply_root_rows, sizeof cbind_reply_root_rows / sizeof cbind_reply_root_rows[0], tok->text);
    } else if (scan->ctx[scan->depth] == CBIND_CTX_RESULT) {
        code = cbind_reply_map_key(cbind_reply_result_rows, sizeof cbind_reply_result_rows / sizeof cbind_reply_result_rows[0], tok->text);
    } else if (scan->ctx[scan->depth] == CBIND_CTX_ITEM) {
        code = cbind_reply_map_key(cbind_reply_item_rows, sizeof cbind_reply_item_rows / sizeof cbind_reply_item_rows[0], tok->text);
    } else {
        return false;
    }
    if (!cbind_reply_take_key(scan, code)) return false;
    scan->pending = code;
    return true;
}

static bool cbind_reply_open_key(cbind_reply_scan *scan, uint8_t key, jpull_kind_t kind, uint8_t *out_next) {
    *out_next = CBIND_CTX_SKIP;
    if (key == CBIND_KEY_RESULT) {
        if (kind != JP_BEGIN_OBJ) return false;
        *out_next = CBIND_CTX_RESULT;
        return true;
    }
    if (key == CBIND_KEY_CONTENT) {
        if (kind != JP_BEGIN_ARR) return false;
        *out_next = CBIND_CTX_CONTENT;
        scan->item_count = 0u;
        return true;
    }
    if (key == CBIND_KEY_ID || key == CBIND_KEY_RPC || key == CBIND_KEY_IS_ERROR ||
        key == CBIND_KEY_TYPE || key == CBIND_KEY_TEXT) {
        return false;
    }
    return true;
}

static bool cbind_reply_open_content(cbind_reply_scan *scan, jpull_kind_t kind, uint8_t *out_next) {
    if (scan->item_count < UINT8_MAX) scan->item_count += 1u;
    *out_next = (scan->item_count == 1u && kind == JP_BEGIN_OBJ) ? CBIND_CTX_ITEM : CBIND_CTX_SKIP;
    return true;
}

static bool cbind_reply_open(cbind_reply_scan *scan, jpull_kind_t kind) {
    uint8_t key = scan->pending;
    uint8_t next = CBIND_CTX_SKIP;
    bool opened = true;
    scan->pending = CBIND_KEY_NONE;
    if (key == CBIND_KEY_NONE && scan->ctx[scan->depth] == CBIND_CTX_CONTENT) {
        opened = cbind_reply_open_content(scan, kind, &next);
    } else if (key == CBIND_KEY_NONE) {
        opened = scan->ctx[scan->depth] == CBIND_CTX_SKIP;
    } else {
        opened = cbind_reply_open_key(scan, key, kind, &next);
    }
    if (!opened || scan->depth + 1u >= CBIND_REPLY_DEPTH_MAX) return false;
    scan->depth += 1u;
    scan->ctx[scan->depth] = next;
    return true;
}

static bool cbind_reply_close(cbind_reply_scan *scan) {
    if (scan->depth == 0u || scan->pending != CBIND_KEY_NONE) return false;
    scan->depth -= 1u;
    return true;
}

static bool cbind_reply_token(cbind_reply_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ || tok->kind == JP_BEGIN_ARR) {
        if (scan->depth == 0u) {
            if (tok->kind != JP_BEGIN_OBJ) return false;
            scan->depth = 1u;
            scan->ctx[1] = CBIND_CTX_ROOT;
            return true;
        }
        return cbind_reply_open(scan, tok->kind);
    }
    if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) return cbind_reply_close(scan);
    if (scan->depth == 0u) return false;
    if (tok->kind == JP_KEY) return cbind_reply_key(scan, tok);
    return cbind_reply_scalar(scan, tok);
}

static bool cbind_reply_complete(const cbind_reply_scan *scan) {
    uint32_t need = cbind_reply_bit(CBIND_KEY_RPC) | cbind_reply_bit(CBIND_KEY_RESULT) |
                    cbind_reply_bit(CBIND_KEY_CONTENT) | cbind_reply_bit(CBIND_KEY_TYPE) |
                    cbind_reply_bit(CBIND_KEY_TEXT);
    if (scan->depth != 0u || (scan->seen_mask & need) != need) return false;
    return (scan->seen_mask & cbind_reply_bit(CBIND_KEY_ERROR)) == 0u;
}

static bool cbind_reply_loop(jpull_t *parser, cbind_reply_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return cbind_reply_complete(scan);
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        if (!cbind_reply_token(scan, &tok)) return false;
    }
}

bool cbind_parse_reply(core_str_t body, unsigned char *work, size_t work_bytes, cbind_reply_parsed *out_reply) {
    cbind_reply_scan scan;
    jpull_t parser;
    size_t max_text = work_bytes / CBIND_REPLY_ROOMS;
    jpull_limits_t limits = {CBIND_REPLY_DEPTH_MAX - 1u, max_text, false};
    if (out_reply == NULL) return false;
    *out_reply = (cbind_reply_parsed){0};
    if (body.ptr == NULL || body.len == 0u || body.len > cbind_reply_text_limit(work_bytes)) return false;
    if (!cbind_reply_room_ok(work, work_bytes)) return false;
    memset(&scan, 0, sizeof scan);
    scan.text_room = (char *)work;
    if (!jpull_init(&parser, work + max_text, work_bytes - max_text, &limits) ||
        !jpull_feed(&parser, body, true) || !cbind_reply_loop(&parser, &scan)) return false;
    *out_reply = (cbind_reply_parsed){.text = (core_str_t){scan.text_room, scan.text_bytes}, .is_error = scan.is_error};
    return true;
}

static bool cbind_decode_args_ok(core_str_t quoted, const unsigned char *work, size_t work_bytes) {
    return work_bytes >= (size_t)WORK_CONTENT_TEXT_MAX * CBIND_REPLY_ROOMS &&
           cbind_reply_room_ok(work, work_bytes) && cbind_reply_quoted_ok(quoted);
}

bool cbind_decode_json_string(core_str_t quoted, unsigned char *work, size_t work_bytes, core_str_t *out_text) {
    jpull_t parser;
    jpull_tok_t tok;
    jpull_tok_t end_tok;
    jpull_limits_t limits = {1u, WORK_CONTENT_TEXT_MAX, false};
    if (out_text == NULL) return false;
    *out_text = (core_str_t){NULL, 0u};
    if (!cbind_decode_args_ok(quoted, work, work_bytes)) return false;
    if (!jpull_init(&parser, work + WORK_CONTENT_TEXT_MAX, work_bytes - WORK_CONTENT_TEXT_MAX, &limits) ||
        !jpull_feed(&parser, quoted, true)) return false;
    if (jpull_next(&parser, &tok) != JP_STRING) return false;
    if (!cbind_reply_copy_token(&tok, (char *)work)) return false;
    if (jpull_next(&parser, &end_tok) != JP_END) return false;
    *out_text = (core_str_t){(const char *)work, tok.text.len};
    return true;
}

uint8_t cbind_refusal_fail_code(core_str_t code) {
    if (cbind_reply_is_lit(code, "not_found")) return WORK_FAIL_BLOB_MISSING;
    if (cbind_reply_is_lit(code, "lease_lost")) return WORK_FAIL_LEASE_LOST;
    if (cbind_reply_is_lit(code, "bad_content")) return WORK_FAIL_BAD_CONTENT;
    return WORK_FAIL_BLOB_FETCH;
}
