#include <string.h>

#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

enum {
    REVIEWS_SEND_CTX_ROOT = 1,
    REVIEWS_SEND_CTX_ERROR = 2,
    REVIEWS_SEND_CTX_SKIP = 3,
    REVIEWS_SEND_KEY_NONE = 0,
    REVIEWS_SEND_KEY_COMMENT = 1,
    REVIEWS_SEND_KEY_ERROR = 2,
    REVIEWS_SEND_KEY_CODE = 3,
    REVIEWS_SEND_ERROR_CODE_MAX = 999
};

typedef struct reviews_send_scan {
    reviews_send_json_doc *doc;
    uint8_t ctx[REVIEWS_SEND_JSON_DEPTH];
    uint8_t pending_key;
    uint8_t reserved;
    uint16_t depth;
} reviews_send_scan;

static bool reviews_send_key_eq(core_str_t slice, const char *lit) {
    size_t len = strlen(lit);
    return slice.ptr != NULL && slice.len == len && memcmp(slice.ptr, lit, len) == 0;
}

static bool reviews_send_parse_u64(core_str_t text, uint64_t *value) {
    uint64_t acc = 0U;
    if (text.ptr == NULL || text.len == 0U || text.len > 20U) return false;
    for (size_t pos = 0U; pos < text.len; pos++) {
        unsigned char sym = (unsigned char)text.ptr[pos];
        uint64_t digit;
        if (sym < (unsigned char)'0' || sym > (unsigned char)'9') return false;
        digit = (uint64_t)(sym - (unsigned char)'0');
        if (acc > (UINT64_MAX - digit) / 10U) return false;
        acc = acc * 10U + digit;
    }
    *value = acc;
    return true;
}

static uint8_t reviews_send_key_of(uint8_t context, core_str_t key) {
    if (context == REVIEWS_SEND_CTX_ROOT) {
        if (reviews_send_key_eq(key, "comment")) return REVIEWS_SEND_KEY_COMMENT;
        if (reviews_send_key_eq(key, "error")) return REVIEWS_SEND_KEY_ERROR;
        return REVIEWS_SEND_KEY_NONE;
    }
    if (context == REVIEWS_SEND_CTX_ERROR && reviews_send_key_eq(key, "code")) return REVIEWS_SEND_KEY_CODE;
    return REVIEWS_SEND_KEY_NONE;
}

static uint32_t reviews_send_clamp_u32(uint64_t val, uint64_t max_val) {
    uint64_t clamped = val > max_val ? max_val : val;
    uint32_t out = 0U;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

static void reviews_send_store_code(reviews_send_json_doc *doc, const jpull_tok_t *tok) {
    uint64_t val = 0U;
    if (tok->kind != JP_NUMBER || tok->overlong || doc->has_error_code != 0U ||
        !reviews_send_parse_u64(tok->text, &val) || val > REVIEWS_SEND_ERROR_CODE_MAX) {
        doc->malformed = 1U;
        return;
    }
    doc->has_error_code = 1U;
    doc->error_code = reviews_send_clamp_u32(val, REVIEWS_SEND_ERROR_CODE_MAX);
}

static void reviews_send_scalar_comment(reviews_send_json_doc *doc, const jpull_tok_t *tok) {
    if (doc->comment_state != 0U || tok->kind != JP_STRING) doc->malformed = 1U;
    else doc->comment_state = 1U;
}

static void reviews_send_scalar(reviews_send_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending_key;
    scan->pending_key = REVIEWS_SEND_KEY_NONE;
    if (scan->depth == 0U) {
        scan->doc->malformed = 1U;
        return;
    }
    if (key == REVIEWS_SEND_KEY_COMMENT) reviews_send_scalar_comment(scan->doc, tok);
    else if (key == REVIEWS_SEND_KEY_CODE) reviews_send_store_code(scan->doc, tok);
    else if (key == REVIEWS_SEND_KEY_ERROR) scan->doc->malformed = 1U;
}

static uint8_t reviews_send_obj_ctx(reviews_send_scan *scan, uint8_t key) {
    if (scan->depth == 0U) {
        if (scan->doc->saw_root != 0U) scan->doc->malformed = 1U;
        scan->doc->saw_root = 1U;
        return REVIEWS_SEND_CTX_ROOT;
    }
    if (scan->ctx[scan->depth] == REVIEWS_SEND_CTX_ROOT && key == REVIEWS_SEND_KEY_ERROR) {
        if (scan->doc->has_error != 0U) scan->doc->malformed = 1U;
        scan->doc->has_error = 1U;
        return REVIEWS_SEND_CTX_ERROR;
    }
    if (key == REVIEWS_SEND_KEY_COMMENT || key == REVIEWS_SEND_KEY_CODE) scan->doc->malformed = 1U;
    return REVIEWS_SEND_CTX_SKIP;
}

static void reviews_send_begin_obj(reviews_send_scan *scan) {
    uint8_t key = scan->pending_key;
    uint8_t next_ctx = reviews_send_obj_ctx(scan, key);
    scan->pending_key = REVIEWS_SEND_KEY_NONE;
    if (scan->depth + 1U >= REVIEWS_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = next_ctx;
}

static void reviews_send_begin_arr(reviews_send_scan *scan) {
    uint8_t key = scan->pending_key;
    scan->pending_key = REVIEWS_SEND_KEY_NONE;
    if (scan->depth == 0U || key == REVIEWS_SEND_KEY_COMMENT || key == REVIEWS_SEND_KEY_ERROR ||
        key == REVIEWS_SEND_KEY_CODE) {
        if (scan->depth > 0U && key == REVIEWS_SEND_KEY_ERROR) scan->doc->has_error = 1U;
        scan->doc->malformed = 1U;
        return;
    }
    if (scan->depth + 1U >= REVIEWS_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = REVIEWS_SEND_CTX_SKIP;
}

static void reviews_send_token(reviews_send_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ) reviews_send_begin_obj(scan);
    else if (tok->kind == JP_BEGIN_ARR) reviews_send_begin_arr(scan);
    else if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (scan->depth == 0U) scan->doc->malformed = 1U;
        else scan->depth -= 1U;
        scan->pending_key = REVIEWS_SEND_KEY_NONE;
    } else if (tok->kind == JP_KEY) {
        if (scan->depth == 0U) scan->doc->malformed = 1U;
        else scan->pending_key = tok->overlong ? REVIEWS_SEND_KEY_NONE
                                               : reviews_send_key_of(scan->ctx[scan->depth], tok->text);
    } else {
        reviews_send_scalar(scan, tok);
    }
}

static bool reviews_send_drain_tokens(reviews_send_parse_work *work, reviews_send_scan *scan) {
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &work->tok);
        if (kind == JP_END) return scan->depth == 0U && scan->doc->saw_root != 0U;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        reviews_send_token(scan, &work->tok);
        if (work->doc.malformed != 0U) return false;
    }
}

bool reviews_send_parse_json(reviews_send_parse_work *work, core_str_t body) {
    jpull_limits_t limits = {JPULL_MAX_DEPTH, SIZE_MAX, true};
    reviews_send_scan scan = {.doc = &work->doc};
    memset(&work->doc, 0, sizeof work->doc);
    if (body.ptr == NULL || body.len == 0U) return false;
    if (!jpull_init(&work->pull, work->scratch, sizeof work->scratch, &limits)) return false;
    if (!jpull_feed(&work->pull, body, true)) return false;
    return reviews_send_drain_tokens(work, &scan);
}
