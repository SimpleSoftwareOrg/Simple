#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/shared/club_calls_parse/src/club_calls_parse_internal.h"

enum {
    CLUB_JSON_DEPTH_MAX = 68, CLUB_OUTER_SAVE_MAX = 16384, CLUB_OUTER_SCRATCH_MAX = 16384,
    CLUB_OKEY_NONE = 0, CLUB_OKEY_JSONRPC = 1, CLUB_OKEY_RESULT = 2, CLUB_OKEY_ERROR = 3,
    CLUB_OKEY_CONTENT = 4, CLUB_OKEY_IS_ERROR = 5, CLUB_OKEY_TYPE = 6, CLUB_OKEY_TEXT = 7,
    CLUB_OKEY_MESSAGE = 8, CLUB_OKEY_CODE = 9
};

enum {
    CLUB_CTX_ROOT = 1, CLUB_CTX_RESULT = 2, CLUB_CTX_CONTENT = 3, CLUB_CTX_ITEM = 4, CLUB_CTX_ERROR = 5, CLUB_CTX_OTHER = 9
};

typedef struct club_outer_scan {
    club_calls_outer_out *outer;
    unsigned char *save_room;
    size_t save_cap;
    uint8_t ctx[CLUB_JSON_DEPTH_MAX];
    uint16_t depth;
    uint8_t pending, has_rpc, has_result, has_error, has_is_error;
    uint8_t has_text, has_type, is_text_item, in_first_item, item_count, failed, err_code;
} club_outer_scan;

static bool club_calls_contains_ci(core_str_t hay, const char *needle) {
    size_t nlen = strlen(needle);
    if (hay.ptr == NULL || nlen == 0u || hay.len < nlen) return false;
    for (size_t start = 0u; start + nlen <= hay.len; start++) {
        size_t match = 0u;
        while (match < nlen && core_ascii_lower(hay.ptr[start + match]) == needle[match]) match += 1u;
        if (match == nlen) return true;
    }
    return false;
}

uint8_t club_calls_classify_error(core_str_t text) {
    static const club_calls_key_row rules[] = {
        {"lease_lost", CLUB_VERDICT_LEASE_LOST}, {"wrong_lease", CLUB_VERDICT_LEASE_LOST},
        {"lease_expired", CLUB_VERDICT_LEASE_LOST}, {"lease lost", CLUB_VERDICT_LEASE_LOST},
        {"job_unknown", CLUB_VERDICT_JOB_UNKNOWN}, {"unknown_job", CLUB_VERDICT_JOB_UNKNOWN},
        {"not_found", CLUB_VERDICT_JOB_UNKNOWN}, {"job unknown", CLUB_VERDICT_JOB_UNKNOWN},
        {"not_allowed", CLUB_VERDICT_NOT_ALLOWED}, {"unauthorized", CLUB_VERDICT_NOT_ALLOWED},
        {"not allowed", CLUB_VERDICT_NOT_ALLOWED}, {"bad_content", CLUB_VERDICT_NOT_SENDABLE}};
    for (size_t index = 0u; index < sizeof rules / sizeof rules[0]; index++) {
        if (club_calls_contains_ci(text, rules[index].name)) return rules[index].code;
    }
    return CLUB_VERDICT_REFUSED;
}

uint8_t club_calls_refusal_why(core_str_t text) {
    static const club_calls_key_row rules[] = {
        {"the post was withdrawn", CLUB_WHY_WITHDRAWN}, {"the event was cancelled", CLUB_WHY_CANCELLED},
        {"the event moved", CLUB_WHY_MOVED}, {"the event is gone", CLUB_WHY_EVENT_GONE},
        {"the event is over", CLUB_WHY_EVENT_OVER}, {"the event is not public", CLUB_WHY_NOT_PUBLIC},
        {"nobody has approved", CLUB_WHY_NOT_APPROVED}, {"changed after the approval", CLUB_WHY_CHANGED},
        {"the channel is switched off", CLUB_WHY_CHANNEL_OFF}, {"already closed", CLUB_WHY_CLOSED},
        {"not known here", CLUB_WHY_NOT_KNOWN}};
    if (club_calls_classify_error(text) != CLUB_VERDICT_NOT_SENDABLE) return CLUB_WHY_NONE;
    for (size_t index = 0u; index < sizeof rules / sizeof rules[0]; index++) {
        if (club_calls_contains_ci(text, rules[index].name)) return rules[index].code;
    }
    return CLUB_WHY_OTHER;
}

static uint8_t club_calls_outer_key(uint8_t ctx, core_str_t key) {
    static const club_calls_key_row root_rows[] = {
        {"jsonrpc", CLUB_OKEY_JSONRPC}, {"result", CLUB_OKEY_RESULT}, {"error", CLUB_OKEY_ERROR}};
    static const club_calls_key_row res_rows[] = {{"content", CLUB_OKEY_CONTENT}, {"isError", CLUB_OKEY_IS_ERROR}};
    static const club_calls_key_row item_rows[] = {{"type", CLUB_OKEY_TYPE}, {"text", CLUB_OKEY_TEXT}};
    static const club_calls_key_row err_rows[] = {{"message", CLUB_OKEY_MESSAGE}, {"code", CLUB_OKEY_CODE}};
    if (ctx == CLUB_CTX_ROOT) return club_calls_lookup_key(root_rows, sizeof root_rows / sizeof root_rows[0], key);
    if (ctx == CLUB_CTX_RESULT) return club_calls_lookup_key(res_rows, sizeof res_rows / sizeof res_rows[0], key);
    if (ctx == CLUB_CTX_ITEM) return club_calls_lookup_key(item_rows, sizeof item_rows / sizeof item_rows[0], key);
    return ctx == CLUB_CTX_ERROR ? club_calls_lookup_key(err_rows, sizeof err_rows / sizeof err_rows[0], key) : 0u;
}

static void club_calls_outer_item_type(club_outer_scan *scan, const jpull_tok_t *tok) {
    if (scan->has_type != 0u) {
        scan->failed = 1u;
        return;
    }
    scan->has_type = 1u;
    scan->is_text_item = (tok->kind == JP_STRING && club_calls_str_lit(tok->text, "text")) ? 1u : 0u;
}

static void club_calls_outer_item_text(club_outer_scan *scan, const jpull_tok_t *tok) {
    if (scan->has_text != 0u || tok->kind != JP_STRING || tok->overlong || tok->text.len > scan->save_cap) {
        scan->failed = 1u;
        return;
    }
    if (tok->text.len > 0u) memcpy(scan->save_room, tok->text.ptr, tok->text.len);
    scan->outer->text = (core_str_t){(const char *)scan->save_room, tok->text.len};
    scan->has_text = 1u;
}

static void club_calls_outer_item_scalar(club_outer_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    if (key == CLUB_OKEY_TYPE) {
        club_calls_outer_item_type(scan, tok);
        return;
    }
    club_calls_outer_item_text(scan, tok);
}

static void club_calls_outer_is_error(club_outer_scan *scan, const jpull_tok_t *tok) {
    bool is_bool = tok->kind == JP_TRUE || tok->kind == JP_FALSE;
    if (scan->has_is_error != 0u || !is_bool) scan->failed = 1u;
    scan->has_is_error = 1u;
    scan->outer->is_error = tok->kind == JP_TRUE ? 1u : 0u;
}

static void club_calls_outer_root_scalar(club_outer_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    if (key == CLUB_OKEY_JSONRPC) {
        if (scan->has_rpc != 0u || tok->kind != JP_STRING || !club_calls_str_lit(tok->text, "2.0")) scan->failed = 1u;
        scan->has_rpc = 1u;
    } else if (key == CLUB_OKEY_IS_ERROR) {
        club_calls_outer_is_error(scan, tok);
    } else if (key == CLUB_OKEY_MESSAGE && tok->kind == JP_STRING) {
        scan->err_code = club_calls_classify_error(tok->text);
    }
}

static uint8_t club_calls_outer_res_err(club_outer_scan *scan, uint8_t key) {
    if (scan->has_result != 0u || scan->has_error != 0u) scan->failed = 1u;
    if (key == CLUB_OKEY_RESULT) {
        scan->has_result = 1u;
        return CLUB_CTX_RESULT;
    }
    scan->has_error = 1u;
    scan->outer->rpc_error = 1u;
    return CLUB_CTX_ERROR;
}

static uint8_t club_calls_outer_next_obj(club_outer_scan *scan, uint8_t key) {
    uint8_t cur = scan->ctx[scan->depth];
    if (scan->depth == 0u) return CLUB_CTX_ROOT;
    if (cur == CLUB_CTX_ROOT && (key == CLUB_OKEY_RESULT || key == CLUB_OKEY_ERROR)) return club_calls_outer_res_err(scan, key);
    if (cur != CLUB_CTX_CONTENT) return CLUB_CTX_OTHER;
    scan->item_count = core_at_most_u8((uint64_t)scan->item_count + 1u, UINT8_MAX);
    scan->in_first_item = scan->item_count == 1u ? 1u : 0u;
    return CLUB_CTX_ITEM;
}

static void club_calls_outer_open(club_outer_scan *scan, bool is_array) {
    uint8_t key = scan->pending;
    uint8_t next_ctx = CLUB_CTX_OTHER;
    scan->pending = CLUB_OKEY_NONE;
    if (scan->depth + 1u >= CLUB_JSON_DEPTH_MAX || (is_array && scan->depth == 0u)) {
        scan->failed = 1u;
        return;
    }
    if (is_array && scan->ctx[scan->depth] == CLUB_CTX_RESULT && key == CLUB_OKEY_CONTENT) next_ctx = CLUB_CTX_CONTENT;
    else if (!is_array) next_ctx = club_calls_outer_next_obj(scan, key);
    scan->depth += 1u;
    scan->ctx[scan->depth] = next_ctx;
}

static void club_calls_outer_close(club_outer_scan *scan) {
    if (scan->depth == 0u) {
        scan->failed = 1u;
        return;
    }
    if (scan->ctx[scan->depth] == CLUB_CTX_ITEM) scan->in_first_item = 0u;
    scan->depth -= 1u;
    scan->pending = CLUB_OKEY_NONE;
}

static bool club_calls_outer_bracket(club_outer_scan *scan, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        club_calls_outer_open(scan, kind == JP_BEGIN_ARR);
        return true;
    }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        club_calls_outer_close(scan);
        return true;
    }
    return false;
}

static void club_calls_outer_token(club_outer_scan *scan, const jpull_tok_t *tok) {
    uint8_t key;
    if (club_calls_outer_bracket(scan, tok->kind)) return;
    if (tok->kind == JP_KEY) {
        scan->pending = tok->overlong ? 0u : club_calls_outer_key(scan->ctx[scan->depth], tok->text);
        return;
    }
    key = scan->pending;
    scan->pending = CLUB_OKEY_NONE;
    if (key >= CLUB_OKEY_RESULT && key <= CLUB_OKEY_CONTENT) scan->failed = 1u;
    else if (scan->in_first_item != 0u && (key == CLUB_OKEY_TYPE || key == CLUB_OKEY_TEXT)) {
        club_calls_outer_item_scalar(scan, key, tok);
    } else {
        club_calls_outer_root_scalar(scan, key, tok);
    }
}

__attribute__((noinline)) static bool club_calls_outer_loop(jpull_t *parser, club_outer_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        club_calls_outer_token(scan, &tok);
        if (scan->failed != 0u) return false;
    }
}

static bool club_calls_outer_finish(const club_outer_scan *scan, club_calls_outer_out *outer) {
    if (scan->depth != 0u || scan->has_rpc == 0u) return false;
    if (scan->has_error != 0u) {
        outer->err_code = scan->err_code == 0u ? CLUB_VERDICT_REFUSED : scan->err_code;
        return true;
    }
    return scan->has_result != 0u && scan->has_text != 0u && scan->is_text_item != 0u;
}

bool club_calls_json_parse_outer(core_str_t body, unsigned char *text_room, size_t text_cap,
                                 club_calls_outer_out *outer) {
    jpull_t parser;
    jpull_limits_t limits = {JPULL_MAX_DEPTH, CLUB_OUTER_SAVE_MAX, false};
    club_outer_scan scan = {.outer = outer, .save_room = text_room, .save_cap = CLUB_OUTER_SAVE_MAX};
    memset(outer, 0, sizeof *outer);
    if (body.ptr == NULL || body.len == 0u || text_room == NULL ||
        text_cap < (size_t)CLUB_OUTER_SAVE_MAX + CLUB_OUTER_SCRATCH_MAX) return false;
    if (!jpull_init(&parser, text_room + CLUB_OUTER_SAVE_MAX, CLUB_OUTER_SCRATCH_MAX, &limits) ||
        !jpull_feed(&parser, body, true) || !club_calls_outer_loop(&parser, &scan)) return false;
    return club_calls_outer_finish(&scan, outer);
}
