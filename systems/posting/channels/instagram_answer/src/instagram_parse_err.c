#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

typedef struct err_walk {
    instagram_graph_error *dest;
    uint32_t depth;
    uint8_t in_error;
    uint8_t expect;
    uint8_t seen_error;
    uint8_t seen_code;
    uint8_t seen_subcode;
    uint8_t reserved[3];
} err_walk;

enum {
    ERR_EXPECT_NONE = 0,
    ERR_EXPECT_ERROR_OBJ = 1,
    ERR_EXPECT_CODE = 2,
    ERR_EXPECT_SUBCODE = 3,
    ERR_EXPECT_MESSAGE = 4
};

enum { ERR_DEPTH_ERROR = 2 };

static bool parse_u32_tok(const jpull_tok_t *tok, uint32_t *dest) {
    if (tok->overlong || tok->kind != JP_NUMBER) return false;
    return posting_media_parse_u32(tok->text, dest);
}

static void handle_err_key(err_walk *walk, const jpull_tok_t *tok) {
    if (tok->overlong) return;
    if (walk->depth == 1 && core_str_eq(tok->text, core_str_from_cstr("error"))) {
        if (walk->seen_error != 0) { walk->dest->malformed = true; return; }
        walk->seen_error = 1;
        walk->dest->has_error = true;
        walk->expect = ERR_EXPECT_ERROR_OBJ;
    } else if (walk->in_error != 0 && walk->depth == ERR_DEPTH_ERROR) {
        if (core_str_eq(tok->text, core_str_from_cstr("code"))) walk->expect = ERR_EXPECT_CODE;
        else if (core_str_eq(tok->text, core_str_from_cstr("error_subcode"))) walk->expect = ERR_EXPECT_SUBCODE;
        else if (core_str_eq(tok->text, core_str_from_cstr("message"))) walk->expect = ERR_EXPECT_MESSAGE;
    }
}

static void store_error_message(instagram_graph_error *dest, core_str_t text) {
    size_t keep = text.len;
    if (keep > CHANNELS_REFUSAL_TEXT_MAX) keep = CHANNELS_REFUSAL_TEXT_MAX;
    memcpy(dest->message, text.ptr, keep);
    dest->msg_bytes = posting_media_to_u8(keep);
}

static void handle_err_string(err_walk *walk, const jpull_tok_t *tok) {
    if (walk->expect == ERR_EXPECT_MESSAGE) {
        if (!tok->overlong && walk->dest->msg_bytes == 0 && tok->text.len > 0) {
            store_error_message(walk->dest, tok->text);
        }
    } else if (walk->expect != ERR_EXPECT_NONE) {
        walk->dest->malformed = true;
    }
    walk->expect = ERR_EXPECT_NONE;
}

static void handle_err_number(err_walk *walk, const jpull_tok_t *tok) {
    uint32_t val = 0;
    if (walk->expect == ERR_EXPECT_CODE) {
        if (walk->seen_code != 0 || !parse_u32_tok(tok, &val)) { walk->dest->malformed = true; return; }
        walk->seen_code = 1;
        walk->dest->has_code = true;
        walk->dest->code = val;
    } else if (walk->expect == ERR_EXPECT_SUBCODE) {
        if (walk->seen_subcode != 0 || !parse_u32_tok(tok, &val)) { walk->dest->malformed = true; return; }
        walk->seen_subcode = 1;
        walk->dest->has_subcode = true;
        walk->dest->subcode = val;
    } else if (walk->expect == ERR_EXPECT_ERROR_OBJ) {
        walk->dest->malformed = true;
    }
    walk->expect = ERR_EXPECT_NONE;
}

static void handle_err_open(err_walk *walk, jpull_kind_t kind) {
    walk->depth++;
    if (kind == JP_BEGIN_OBJ && walk->expect == ERR_EXPECT_ERROR_OBJ && walk->depth == ERR_DEPTH_ERROR) {
        walk->in_error = 1;
        walk->dest->valid_object = true;
    } else if (walk->expect != ERR_EXPECT_NONE) {
        walk->dest->malformed = true;
    }
    walk->expect = ERR_EXPECT_NONE;
}

static void handle_err_close(err_walk *walk, jpull_kind_t kind) {
    if (kind == JP_END_OBJ && walk->in_error != 0 && walk->depth == ERR_DEPTH_ERROR) walk->in_error = 0;
    if (walk->depth > 0) walk->depth--;
    walk->expect = ERR_EXPECT_NONE;
}

static void handle_err_tok(err_walk *walk, const jpull_tok_t *tok) {
    jpull_kind_t kind = tok->kind;
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) { handle_err_open(walk, kind); return; }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) { handle_err_close(walk, kind); return; }
    if (kind == JP_KEY) { handle_err_key(walk, tok); return; }
    if (kind == JP_NUMBER) { handle_err_number(walk, tok); return; }
    if (kind == JP_STRING) { handle_err_string(walk, tok); return; }
    if (walk->expect != ERR_EXPECT_NONE) walk->dest->malformed = true;
    walk->expect = ERR_EXPECT_NONE;
}

static bool init_err_pull(jpull_t *pull, core_str_t body, instagram_parse_work *work) {
    jpull_limits_t limits = {.max_depth = INSTAGRAM_PARSE_DEPTH_MAX, .max_string = INSTAGRAM_PARSE_TOK_CAP, .skip_overlong = true};
    if (body.len == 0 || body.ptr == NULL || work == NULL) return false;
    return jpull_init(pull, work->tok_room, sizeof work->tok_room, &limits) && jpull_feed(pull, body, true);
}

bool instagram_parse_graph_error(core_str_t body, instagram_parse_work *work, instagram_graph_error *dest) {
    jpull_t pull;
    jpull_tok_t tok;
    err_walk walk = {.dest = dest};
    memset(dest, 0, sizeof *dest);
    if (!init_err_pull(&pull, body, work) || jpull_next(&pull, &tok) != JP_BEGIN_OBJ) {
        dest->malformed = true;
        return false;
    }
    handle_err_tok(&walk, &tok);
    while (jpull_next(&pull, &tok) != JP_END) {
        if (tok.kind == JP_ERROR || tok.kind == JP_NEED_MORE) { dest->malformed = true; return false; }
        handle_err_tok(&walk, &tok);
        if (dest->malformed) return false;
    }
    return true;
}

static bool is_rate_limit(const instagram_graph_error *err, uint16_t http_status) {
    uint32_t code = err->code;
    if (http_status == INSTAGRAM_HTTP_TOO_MANY) return true;
    if (code == INSTAGRAM_GRAPH_CODE_RATE_4 || code == INSTAGRAM_GRAPH_CODE_RATE_17) return true;
    if (code == INSTAGRAM_GRAPH_CODE_RATE_32 || code == INSTAGRAM_GRAPH_CODE_RATE_613) return true;
    return code == INSTAGRAM_GRAPH_CODE_RATE_9 && err->has_subcode && err->subcode == INSTAGRAM_GRAPH_SUBCODE_DAY_LIMIT;
}

static bool is_auth_or_perm(uint32_t code) {
    if (code == INSTAGRAM_GRAPH_CODE_AUTH || code == INSTAGRAM_GRAPH_CODE_PERM_10) return true;
    return code >= INSTAGRAM_GRAPH_CODE_PERM_FIRST && code <= INSTAGRAM_GRAPH_CODE_PERM_LAST;
}

static bool is_not_ready_step_two(const instagram_call_record *record, const instagram_graph_error *err) {
    if (record->operation != CHANNELS_OP_PUBLISH_STEP) return false;
    if (err->code == INSTAGRAM_GRAPH_CODE_NOT_READY) return true;
    return err->has_subcode && err->subcode == INSTAGRAM_GRAPH_SUBCODE_NOT_READY;
}

static bool is_server_or_temp(uint32_t code, uint16_t http_status) {
    if (code == INSTAGRAM_GRAPH_CODE_TEMP_1 || code == INSTAGRAM_GRAPH_CODE_TEMP_2) return true;
    return http_status >= INSTAGRAM_HTTP_SERVER_MIN && http_status <= INSTAGRAM_HTTP_SERVER_MAX;
}

static uint8_t classify_error_code(const instagram_call_record *record, const instagram_graph_error *err,
                                   uint16_t http_status) {
    uint32_t code = err->code;
    if (is_auth_or_perm(code)) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (is_rate_limit(err, http_status) || is_not_ready_step_two(record, err)) return OUTCALL_OUTCOME_LIMITED;
    if (is_server_or_temp(code, http_status)) return OUTCALL_OUTCOME_UNKNOWN;
    if (code == INSTAGRAM_GRAPH_CODE_CONTENT_100 || code == INSTAGRAM_GRAPH_CODE_CONTENT_36003) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    return OUTCALL_OUTCOME_BAD_ANSWER;
}

void instagram_classify_graph_error(const instagram_call_record *record, const instagram_graph_error *err,
                                    uint16_t http_status, instagram_parse_outcome *outcome) {
    channels_done_arg done;
    memset(&done, 0, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    if (err->malformed || !err->valid_object || !err->has_code) {
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        memcpy(outcome->result.done_arg, &done, sizeof done);
        return;
    }
    done.error_code = err->code;
    outcome->error_subcode = err->has_subcode ? err->subcode : 0;
    outcome->refusal_bytes = err->msg_bytes;
    if (err->msg_bytes > 0) memcpy(outcome->refusal_text, err->message, err->msg_bytes);
    outcome->result.outcome = classify_error_code(record, err, http_status);
    memcpy(outcome->result.done_arg, &done, sizeof done);
}
