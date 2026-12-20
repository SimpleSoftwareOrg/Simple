#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/channels/viber/src/viber_parse_part.h"

enum {
    VIBER_KEY_NONE = 0,
    VIBER_KEY_STATUS = 1,
    VIBER_KEY_MESSAGE = 2,
    VIBER_KEY_TOKEN = 3,
    VIBER_KEY_HOST = 4,
    VIBER_KEY_OTHER = 5
};

static bool parse_u32_digits(core_str_t text, uint32_t *out_val) {
    uint32_t acc = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > 10) return false;
    if (text.len > 1 && text.ptr[0] == '0') return false;
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char byte_val = (unsigned char)text.ptr[idx];
        uint32_t digit;
        if (byte_val < '0' || byte_val > '9') return false;
        digit = (uint32_t)(byte_val - '0');
        if (acc > (UINT32_MAX - digit) / 10u) return false;
        acc = acc * 10u + digit;
    }
    *out_val = acc;
    return true;
}

static bool parse_token_digits(core_str_t text) {
    bool nonzero = false;
    if (text.ptr == NULL || text.len == 0 || text.len > VIBER_TOKEN_DIGITS_MAX) return false;
    if (text.ptr[0] == '0') return false;
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char byte_val = (unsigned char)text.ptr[idx];
        if (byte_val < '0' || byte_val > '9') return false;
        if (byte_val != '0') nonzero = true;
    }
    return nonzero;
}

static size_t append_sanitized(viber_scan *scan, core_str_t text, size_t offset, size_t written) {
    unsigned char sample[UTF8_MAX_LENGTH];
    size_t avail = text.len - offset;
    size_t take = avail < sizeof sample ? avail : sizeof sample;
    size_t step;
    memcpy(sample, text.ptr + offset, take);
    step = json_utf8_seq_len(sample, take);
    if (step == 0 || step > avail || written + step > VIBER_STATUS_MSG_MAX) return 0;
    if (step == 1 && (sample[0] < 0x20 || sample[0] == 0x7F)) scan->status_message[written] = ' ';
    else memcpy(scan->status_message + written, text.ptr + offset, step);
    return step;
}

static void copy_sanitized_message(viber_scan *scan, core_str_t text) {
    size_t offset = 0;
    size_t written = 0;
    if (text.ptr == NULL || text.len == 0) {
        scan->message_bytes = 0;
        return;
    }
    while (offset < text.len && written < VIBER_STATUS_MSG_MAX) {
        size_t step = append_sanitized(scan, text, offset, written);
        if (step == 0) break;
        written += step;
        offset += step;
    }
    scan->status_message[written] = '\0';
    if (written > VIBER_STATUS_MSG_MAX) written = VIBER_STATUS_MSG_MAX;
    memcpy(&scan->message_bytes, &written, sizeof scan->message_bytes);
}

static uint8_t match_top_key(const jpull_tok_t *tok, viber_scan *scan) {
    if (tok->overlong) return VIBER_KEY_OTHER;
    if (core_str_eq(tok->text, core_str_from_cstr("status"))) {
        scan->bad_shape = scan->status_seen != 0 ? 1 : scan->bad_shape;
        return VIBER_KEY_STATUS;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("status_message"))) {
        scan->bad_shape = scan->message_seen != 0 ? 1 : scan->bad_shape;
        return VIBER_KEY_MESSAGE;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("message_token"))) {
        scan->bad_shape = scan->token_seen != 0 ? 1 : scan->bad_shape;
        return VIBER_KEY_TOKEN;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("chat_hostname"))) {
        scan->bad_shape = scan->host_seen != 0 ? 1 : scan->bad_shape;
        return VIBER_KEY_HOST;
    }
    return VIBER_KEY_OTHER;
}

static void handle_status_value(viber_scan *scan, const jpull_tok_t *tok) {
    scan->status_seen = 1;
    if (tok->kind != JP_NUMBER || tok->overlong || !parse_u32_digits(tok->text, &scan->status_code)) {
        scan->bad_shape = 1;
    }
}

static void handle_token_value(viber_scan *scan, const jpull_tok_t *tok) {
    scan->token_seen = 1;
    if (tok->kind != JP_NUMBER || tok->overlong || !parse_token_digits(tok->text)) {
        scan->bad_shape = 1;
        return;
    }
    if (tok->text.len > VIBER_TOKEN_DIGITS_MAX) {
        scan->bad_shape = 1;
        return;
    }
    memcpy(scan->message_token, tok->text.ptr, tok->text.len);
    scan->message_token[tok->text.len] = '\0';
    memcpy(&scan->token_bytes, &tok->text.len, sizeof scan->token_bytes);
}

static void handle_message_value(viber_scan *scan, const jpull_tok_t *tok) {
    scan->message_seen = 1;
    if (tok->kind != JP_STRING) {
        scan->bad_shape = 1;
        return;
    }
    if (!tok->overlong) copy_sanitized_message(scan, tok->text);
}

static void handle_top_value(viber_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->active_key;
    scan->active_key = VIBER_KEY_NONE;
    if (key == VIBER_KEY_STATUS) {
        handle_status_value(scan, tok);
    } else if (key == VIBER_KEY_TOKEN) {
        handle_token_value(scan, tok);
    } else if (key == VIBER_KEY_MESSAGE) {
        handle_message_value(scan, tok);
    } else if (key == VIBER_KEY_HOST) {
        scan->host_seen = 1;
        if (tok->kind != JP_STRING) scan->bad_shape = 1;
    }
}

static void handle_container_open(viber_scan *scan, const jpull_tok_t *tok) {
    if (scan->depth == 0 && tok->kind != JP_BEGIN_OBJ) {
        scan->bad_shape = 1;
    }
    if (scan->depth == 1 && scan->active_key != VIBER_KEY_OTHER) {
        scan->bad_shape = 1;
    }
    if (scan->depth == 1) scan->active_key = VIBER_KEY_NONE;
    scan->depth += 1;
}

static void step_token(viber_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ || tok->kind == JP_BEGIN_ARR) {
        handle_container_open(scan, tok);
        return;
    }
    if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (scan->depth > 0) scan->depth -= 1;
        return;
    }
    if (scan->depth == 0) {
        scan->bad_shape = 1;
        return;
    }
    if (scan->depth == 1 && tok->kind == JP_KEY) {
        scan->active_key = match_top_key(tok, scan);
        return;
    }
    if (scan->depth == 1) handle_top_value(scan, tok);
}

static bool scan_json_body(core_str_t body, viber_parse_work *work) {
    jpull_limits_t limits = jpull_limits_default();
    jpull_tok_t tok;
    limits.skip_overlong = true;
    memset(&work->scan, 0, sizeof work->scan);
    if (!jpull_init(&work->parser, work->json_scratch, sizeof work->json_scratch, &limits)) return false;
    if (!jpull_feed(&work->parser, body, true)) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->parser, &tok);
        if (kind == JP_END) return work->scan.bad_shape == 0 && work->scan.depth == 0;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        step_token(&work->scan, &tok);
        if (work->scan.bad_shape != 0) return false;
    }
}

static void classify_success(const viber_scan *scan, viber_parsed *out_parsed) {
    core_str_t msg = {scan->status_message, scan->message_bytes};
    if (scan->message_seen == 0 || !core_str_eq(msg, core_str_from_cstr("ok")) ||
        scan->token_seen == 0 || scan->token_bytes == 0) {
        out_parsed->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        return;
    }
    out_parsed->outcome = OUTCALL_OUTCOME_OK;
    out_parsed->token_bytes = scan->token_bytes;
    memcpy(out_parsed->message_token, scan->message_token, scan->token_bytes);
}

static void classify_status_code(const viber_scan *scan, viber_parsed *out_parsed) {
    uint32_t code = scan->status_code;
    out_parsed->status_code = code;
    out_parsed->exchanged = 1;
    if (code == VIBER_STATUS_OK) {
        classify_success(scan, out_parsed);
        return;
    }
    if (code == VIBER_STATUS_INVALID_URL || code == VIBER_STATUS_BAD_DATA ||
        code == VIBER_STATUS_MISSING_DATA || code == VIBER_STATUS_BLOCKED) {
        out_parsed->outcome = OUTCALL_OUTCOME_REFUSED;
    } else if (code == VIBER_STATUS_INVALID_TOKEN || code == VIBER_STATUS_NOT_ALLOWED) {
        out_parsed->outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    } else if (code == VIBER_STATUS_TOO_MANY) {
        out_parsed->outcome = OUTCALL_OUTCOME_LIMITED;
        out_parsed->retry_after_s = VIBER_RATE_LIMIT_WAIT_S;
    } else {
        out_parsed->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    }
}

static void copy_parsed_from_scan(const viber_scan *scan, viber_parsed *out_parsed) {
    if (scan->message_bytes > 0) {
        out_parsed->message_bytes = scan->message_bytes;
        memcpy(out_parsed->status_message, scan->status_message, scan->message_bytes);
    }
    classify_status_code(scan, out_parsed);
}

void viber_parse_body(core_str_t body, viber_parse_scratch *scratch, viber_parsed *out_parsed) {
    void *raw;
    viber_parse_work *work;
    memset(out_parsed, 0, sizeof *out_parsed);
    out_parsed->exchanged = 1;
    out_parsed->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    if (scratch == NULL || body.ptr == NULL || body.len == 0) return;
    raw = scratch->bytes;
    work = raw;
    if (!scan_json_body(body, work) || work->scan.status_seen == 0) return;
    copy_parsed_from_scan(&work->scan, out_parsed);
}
