#include <string.h>

#include "systems/inbox/sources/telegram_send/src/telegram_send_internal.h"

enum {
    TG_SEND_CTX_ROOT = 1,
    TG_SEND_CTX_RESULT = 2,
    TG_SEND_CTX_PARAMS = 3,
    TG_SEND_CTX_SKIP = 4,
    TG_SEND_RES_ABSENT = 0,
    TG_SEND_RES_OBJ = 1,
    TG_SEND_RES_OTHER = 2,
    TG_SEND_KEY_NONE = 0,
    TG_SEND_KEY_OK = 1,
    TG_SEND_KEY_RESULT = 2,
    TG_SEND_KEY_ERROR_CODE = 3,
    TG_SEND_KEY_PARAMETERS = 4,
    TG_SEND_KEY_MESSAGE_ID = 5,
    TG_SEND_KEY_RETRY_AFTER = 6
};

typedef struct telegram_send_scan {
    telegram_send_json_doc *doc;
    uint8_t ctx[TELEGRAM_SEND_JSON_DEPTH];
    uint8_t pending_key;
    uint8_t reserved;
    uint16_t depth;
} telegram_send_scan;

static bool telegram_send_key_eq(core_str_t slice, const char *lit) {
    size_t len = strlen(lit);
    return slice.ptr != NULL && slice.len == len && memcmp(slice.ptr, lit, len) == 0;
}

static bool telegram_send_parse_u64(core_str_t text, uint64_t *value) {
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

static uint8_t telegram_send_root_key(core_str_t key) {
    if (telegram_send_key_eq(key, "ok")) return TG_SEND_KEY_OK;
    if (telegram_send_key_eq(key, "result")) return TG_SEND_KEY_RESULT;
    if (telegram_send_key_eq(key, "error_code")) return TG_SEND_KEY_ERROR_CODE;
    if (telegram_send_key_eq(key, "parameters")) return TG_SEND_KEY_PARAMETERS;
    return TG_SEND_KEY_NONE;
}

static uint8_t telegram_send_key_of(uint8_t context, core_str_t key) {
    if (context == TG_SEND_CTX_ROOT) return telegram_send_root_key(key);
    if (context == TG_SEND_CTX_RESULT && telegram_send_key_eq(key, "message_id")) return TG_SEND_KEY_MESSAGE_ID;
    if (context == TG_SEND_CTX_PARAMS && telegram_send_key_eq(key, "retry_after")) return TG_SEND_KEY_RETRY_AFTER;
    return TG_SEND_KEY_NONE;
}

static uint32_t telegram_send_clamp_u32(uint64_t val, uint64_t max_val) {
    uint64_t clamped = val > max_val ? max_val : val;
    uint32_t out = 0U;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

static bool telegram_send_store_msg_id(telegram_send_json_doc *doc, uint64_t val) {
    if (doc->has_message_id != 0U || val == 0U || val > (uint64_t)INT64_MAX) return false;
    doc->has_message_id = 1U;
    doc->message_id = (int64_t)val;
    return true;
}

static bool telegram_send_store_num(telegram_send_json_doc *doc, uint8_t key, uint64_t val) {
    if (key == TG_SEND_KEY_ERROR_CODE) {
        if (doc->has_error_code != 0U || val > UINT32_MAX) return false;
        doc->has_error_code = 1U;
        doc->error_code = telegram_send_clamp_u32(val, UINT32_MAX);
        return true;
    }
    if (key == TG_SEND_KEY_MESSAGE_ID) return telegram_send_store_msg_id(doc, val);
    if (key != TG_SEND_KEY_RETRY_AFTER || doc->has_retry_after != 0U || val == 0U) return false;
    doc->has_retry_after = 1U;
    doc->retry_after_s = telegram_send_clamp_u32(val, TELEGRAM_SEND_RETRY_MAX_S);
    return true;
}

static void telegram_send_scalar_num(telegram_send_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    uint64_t val = 0U;
    if (tok->kind != JP_NUMBER || tok->overlong || !telegram_send_parse_u64(tok->text, &val) ||
        !telegram_send_store_num(scan->doc, key, val)) {
        scan->doc->malformed = 1U;
    }
}

static void telegram_send_scalar_ok(telegram_send_scan *scan, const jpull_tok_t *tok) {
    if (scan->doc->ok_state != 0U || (tok->kind != JP_TRUE && tok->kind != JP_FALSE)) {
        scan->doc->malformed = 1U;
    } else {
        scan->doc->ok_state = tok->kind == JP_TRUE ? 1U : 2U;
    }
}

static void telegram_send_scalar(telegram_send_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending_key;
    scan->pending_key = TG_SEND_KEY_NONE;
    if (key == TG_SEND_KEY_OK) telegram_send_scalar_ok(scan, tok);
    else if (key == TG_SEND_KEY_RESULT) {
        if (scan->doc->result_kind != TG_SEND_RES_ABSENT) scan->doc->malformed = 1U;
        else scan->doc->result_kind = TG_SEND_RES_OTHER;
    } else if (key == TG_SEND_KEY_PARAMETERS) scan->doc->malformed = 1U;
    else if (key != TG_SEND_KEY_NONE) telegram_send_scalar_num(scan, key, tok);
}

static uint8_t telegram_send_obj_ctx(telegram_send_scan *scan, uint8_t key) {
    if (scan->depth == 0U) return TG_SEND_CTX_ROOT;
    if (key == TG_SEND_KEY_RESULT) {
        if (scan->doc->result_kind != TG_SEND_RES_ABSENT) scan->doc->malformed = 1U;
        scan->doc->result_kind = TG_SEND_RES_OBJ;
        return TG_SEND_CTX_RESULT;
    }
    if (key == TG_SEND_KEY_PARAMETERS) {
        if (scan->doc->has_params != 0U) scan->doc->malformed = 1U;
        scan->doc->has_params = 1U;
        return TG_SEND_CTX_PARAMS;
    }
    if (key == TG_SEND_KEY_OK || key == TG_SEND_KEY_ERROR_CODE ||
        key == TG_SEND_KEY_MESSAGE_ID || key == TG_SEND_KEY_RETRY_AFTER) {
        scan->doc->malformed = 1U;
    }
    return TG_SEND_CTX_SKIP;
}

static void telegram_send_begin_obj(telegram_send_scan *scan) {
    uint8_t key = scan->pending_key;
    uint8_t next_ctx = telegram_send_obj_ctx(scan, key);
    scan->pending_key = TG_SEND_KEY_NONE;
    if (scan->depth + 1U >= TELEGRAM_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = next_ctx;
}

static void telegram_send_begin_arr(telegram_send_scan *scan) {
    uint8_t key = scan->pending_key;
    scan->pending_key = TG_SEND_KEY_NONE;
    if (key == TG_SEND_KEY_RESULT && scan->doc->result_kind == TG_SEND_RES_ABSENT) {
        scan->doc->result_kind = TG_SEND_RES_OTHER;
    } else if (scan->depth == 0U || key != TG_SEND_KEY_NONE) {
        scan->doc->malformed = 1U;
    }
    if (scan->depth + 1U >= TELEGRAM_SEND_JSON_DEPTH) {
        scan->doc->malformed = 1U;
        return;
    }
    scan->depth += 1U;
    scan->ctx[scan->depth] = TG_SEND_CTX_SKIP;
}

static void telegram_send_token(telegram_send_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ) telegram_send_begin_obj(scan);
    else if (tok->kind == JP_BEGIN_ARR) telegram_send_begin_arr(scan);
    else if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (scan->depth == 0U) scan->doc->malformed = 1U;
        else scan->depth -= 1U;
        scan->pending_key = TG_SEND_KEY_NONE;
    } else if (tok->kind == JP_KEY) {
        scan->pending_key = tok->overlong ? TG_SEND_KEY_NONE : telegram_send_key_of(scan->ctx[scan->depth], tok->text);
    } else {
        telegram_send_scalar(scan, tok);
    }
}

static bool telegram_send_drain_tokens(telegram_send_parse_work *work, telegram_send_scan *scan) {
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &work->tok);
        if (kind == JP_END) return scan->depth == 0U && work->doc.ok_state != 0U;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        telegram_send_token(scan, &work->tok);
        if (work->doc.malformed != 0U) return false;
    }
}

bool telegram_send_parse_json(telegram_send_parse_work *work, core_str_t body) {
    jpull_limits_t limits = {JPULL_MAX_DEPTH, SIZE_MAX, true};
    telegram_send_scan scan = {.doc = &work->doc};
    memset(&work->doc, 0, sizeof work->doc);
    if (body.ptr == NULL || body.len == 0U) return false;
    if (!jpull_init(&work->pull, work->scratch, sizeof work->scratch, &limits)) return false;
    if (!jpull_feed(&work->pull, body, true)) return false;
    return telegram_send_drain_tokens(work, &scan);
}
