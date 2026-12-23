#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/channels/telegram/src/telegram_parse_part.h"

enum {
    TG_JSON_DEPTH_MAX = 68,
    TG_NO_RIGHTS_PHRASES = 5
};

typedef struct tg_scan {
    telegram_json_doc *doc;
    uint8_t ctx[TG_JSON_DEPTH_MAX];
    uint8_t pending_key;
    uint8_t saw_chat;
    uint8_t reserved;
    uint16_t depth;
} tg_scan;

static bool is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static unsigned char lower_ascii(unsigned char byte) {
    static const unsigned char lower_map[] = "abcdefghijklmnopqrstuvwxyz";
    if (byte >= (unsigned char)'A' && byte <= (unsigned char)'Z') {
        return lower_map[byte - (unsigned char)'A'];
    }
    return byte;
}

static bool says(core_str_t text, const char *needle) {
    size_t bytes = strlen(needle);
    if (text.ptr == NULL || text.len < bytes) return false;
    for (size_t start = 0; start + bytes <= text.len; start++) {
        size_t match = 0;
        while (match < bytes && lower_ascii((unsigned char)text.ptr[start + match]) == (unsigned char)needle[match]) {
            match += 1u;
        }
        if (match == bytes) return true;
    }
    return false;
}

static bool says_no_rights(core_str_t text) {
    static const char *const phrases[TG_NO_RIGHTS_PHRASES] = {
        "chat not found", "administrator rights", "not enough rights", "have no rights", "chat_write_forbidden"};
    for (size_t index = 0; index < TG_NO_RIGHTS_PHRASES; index++) {
        if (says(text, phrases[index])) return true;
    }
    return false;
}

static void save_description(telegram_json_doc *doc, core_str_t text) {
    size_t pos = 0;
    uint8_t out_pos = 0;
    if (text.ptr == NULL || text.len == 0) return;
    while (pos < text.len) {
        size_t seq = json_utf8_seq_len((const unsigned char *)text.ptr + pos, text.len - pos);
        if (seq == 0 || seq > (size_t)(TELEGRAM_DESC_MAX - out_pos)) break;
        if (seq == 1u && ((unsigned char)text.ptr[pos] < 0x20u || (unsigned char)text.ptr[pos] == 0x7Fu)) {
            doc->description[out_pos] = ' ';
            out_pos += 1u;
        } else {
            memcpy(doc->description + out_pos, text.ptr + pos, seq);
            out_pos += seq & UINT8_MAX;
        }
        pos += seq;
    }
    doc->desc_bytes = out_pos;
}

static bool parse_u64_exact(core_str_t text, uint64_t *value) {
    uint64_t acc = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > 20u) return false;
    for (size_t pos = 0; pos < text.len; pos++) {
        unsigned char byte = (unsigned char)text.ptr[pos];
        uint64_t digit;
        if (!is_digit(byte)) return false;
        digit = (uint64_t)(byte - (unsigned char)'0');
        if (acc > (UINT64_MAX - digit) / 10u) return false;
        acc = acc * 10u + digit;
    }
    *value = acc;
    return true;
}

bool telegram_parse_i64(core_str_t text, int64_t *value) {
    bool neg = false;
    size_t start = 0;
    uint64_t mag = 0;
    uint64_t limit = (uint64_t)INT64_MAX;
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') {
        neg = true;
        start = 1u;
        limit += 1u;
    }
    if (!parse_u64_exact((core_str_t){text.ptr + start, text.len - start}, &mag) || mag > limit) return false;
    if (neg && mag == (uint64_t)INT64_MAX + 1u) *value = INT64_MIN;
    else *value = neg ? -(int64_t)mag : (int64_t)mag;
    return true;
}

static bool str_eq(core_str_t slice, const char *lit) {
    size_t len = strlen(lit);
    return slice.ptr != NULL && slice.len == len && memcmp(slice.ptr, lit, len) == 0;
}

static uint8_t key_for_root(core_str_t key) {
    if (str_eq(key, "ok")) return TG_KEY_OK;
    if (str_eq(key, "result")) return TG_KEY_RESULT;
    if (str_eq(key, "error_code")) return TG_KEY_ERROR_CODE;
    if (str_eq(key, "description")) return TG_KEY_DESCRIPTION;
    if (str_eq(key, "parameters")) return TG_KEY_PARAMETERS;
    return TG_KEY_NONE;
}

static uint8_t key_for_chat(core_str_t key) {
    if (str_eq(key, "id")) return TG_KEY_CHAT_ID;
    return str_eq(key, "username") ? TG_KEY_USERNAME : TG_KEY_NONE;
}

static uint8_t key_for_ctx(uint8_t context, core_str_t key) {
    if (context == TG_CTX_ROOT) return key_for_root(key);
    if (context == TG_CTX_RESULT && str_eq(key, "message_id")) return TG_KEY_MESSAGE_ID;
    if (context == TG_CTX_RESULT && str_eq(key, "chat")) return TG_KEY_CHAT;
    if (context == TG_CTX_CHAT) return key_for_chat(key);
    if (context == TG_CTX_PARAMS && str_eq(key, "retry_after")) return TG_KEY_RETRY_AFTER;
    return TG_KEY_NONE;
}

static void handle_scalar_ok(tg_scan *scan, jpull_kind_t kind) {
    if (scan->doc->ok_state != 0 || (kind != JP_TRUE && kind != JP_FALSE)) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->ok_state = kind == JP_TRUE ? 1u : 2u;
}

static void handle_scalar_result(tg_scan *scan, jpull_kind_t kind) {
    if (scan->doc->result_kind != TG_RES_ABSENT) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->result_kind = kind == JP_TRUE ? TG_RES_TRUE : TG_RES_OTHER;
}

static void handle_scalar_error_code(tg_scan *scan, const jpull_tok_t *tok) {
    uint64_t val = 0;
    if (scan->doc->has_error_code != 0 || tok->kind != JP_NUMBER || tok->overlong ||
        !parse_u64_exact(tok->text, &val) || val > UINT32_MAX) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->has_error_code = 1;
    scan->doc->error_code = val & UINT32_MAX;
}

static void handle_scalar_desc(tg_scan *scan, const jpull_tok_t *tok) {
    if (scan->doc->has_desc != 0 || tok->kind != JP_STRING) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->has_desc = 1;
    if (tok->overlong) return;
    if (says(tok->text, "message is not modified")) scan->doc->not_modified = 1;
    if (says_no_rights(tok->text)) scan->doc->said = TG_SAID_NO_RIGHTS;
    if (says(tok->text, "message to delete not found")) scan->doc->said = TG_SAID_MESSAGE_GONE;
    save_description(scan->doc, tok->text);
}

static void handle_scalar_message_id(tg_scan *scan, const jpull_tok_t *tok) {
    uint64_t val = 0;
    if (scan->doc->has_message_id != 0 || tok->kind != JP_NUMBER || tok->overlong ||
        !parse_u64_exact(tok->text, &val) || val == 0 || val > (uint64_t)INT64_MAX) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->has_message_id = 1;
    scan->doc->message_id = val;
}

static void handle_scalar_chat_id(tg_scan *scan, const jpull_tok_t *tok) {
    int64_t val = 0;
    if (scan->doc->has_chat_id != 0) {
        scan->doc->malformed = 1;
        return;
    }
    if (tok->kind == JP_NUMBER && !tok->overlong && telegram_parse_i64(tok->text, &val) && val != 0) {
        scan->doc->has_chat_id = 1;
        scan->doc->chat_id = val;
    }
}

static void handle_scalar_username(tg_scan *scan, const jpull_tok_t *tok) {
    if (scan->doc->has_username != 0) {
        scan->doc->malformed = 1;
        return;
    }
    scan->doc->has_username = 1;
    if (tok->kind != JP_STRING || tok->overlong || tok->text.len > sizeof scan->doc->username) return;
    memcpy(scan->doc->username, tok->text.ptr, tok->text.len);
    scan->doc->user_bytes = tok->text.len & UINT8_MAX;
}

static void handle_scalar_retry(tg_scan *scan, const jpull_tok_t *tok) {
    uint64_t val = 0;
    if (scan->doc->has_retry_after != 0) {
        scan->doc->malformed = 1;
        return;
    }
    if (tok->kind == JP_NUMBER && !tok->overlong && parse_u64_exact(tok->text, &val) && val > 0) {
        scan->doc->has_retry_after = 1;
        scan->doc->retry_after_s = val > CHANNELS_WAIT_MAX_S ? CHANNELS_WAIT_MAX_S : val & UINT32_MAX;
    }
}

static void handle_scalar_inside(tg_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    if (key == TG_KEY_MESSAGE_ID) handle_scalar_message_id(scan, tok);
    else if (key == TG_KEY_CHAT_ID) handle_scalar_chat_id(scan, tok);
    else if (key == TG_KEY_USERNAME) handle_scalar_username(scan, tok);
    else if (key == TG_KEY_RETRY_AFTER) handle_scalar_retry(scan, tok);
}

static void handle_scalar(tg_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending_key;
    scan->pending_key = TG_KEY_NONE;
    if (key == TG_KEY_OK) handle_scalar_ok(scan, tok->kind);
    else if (key == TG_KEY_RESULT) handle_scalar_result(scan, tok->kind);
    else if (key == TG_KEY_ERROR_CODE) handle_scalar_error_code(scan, tok);
    else if (key == TG_KEY_DESCRIPTION) handle_scalar_desc(scan, tok);
    else if (key == TG_KEY_PARAMETERS || key == TG_KEY_CHAT) scan->doc->malformed = 1;
    else handle_scalar_inside(scan, key, tok);
}

static uint8_t enter_obj_ctx(tg_scan *scan, uint8_t key) {
    if (scan->depth == 0) return TG_CTX_ROOT;
    if (key == TG_KEY_RESULT) {
        if (scan->doc->result_kind != TG_RES_ABSENT) scan->doc->malformed = 1;
        scan->doc->result_kind = TG_RES_OBJ;
        return TG_CTX_RESULT;
    }
    if (key == TG_KEY_PARAMETERS) {
        if (scan->doc->has_params != 0) scan->doc->malformed = 1;
        scan->doc->has_params = 1;
        return TG_CTX_PARAMS;
    }
    if (key == TG_KEY_CHAT) {
        if (scan->saw_chat != 0) scan->doc->malformed = 1;
        scan->saw_chat = 1;
        return TG_CTX_CHAT;
    }
    return TG_CTX_SKIP;
}

static void handle_begin_obj(tg_scan *scan) {
    uint8_t key = scan->pending_key;
    uint8_t next_ctx = TG_CTX_SKIP;
    scan->pending_key = TG_KEY_NONE;
    if (key == TG_KEY_OK || key == TG_KEY_ERROR_CODE || key == TG_KEY_DESCRIPTION ||
        key == TG_KEY_MESSAGE_ID || key == TG_KEY_CHAT_ID || key == TG_KEY_RETRY_AFTER) {
        scan->doc->malformed = 1;
    }
    if (scan->depth + 1u >= TG_JSON_DEPTH_MAX) {
        scan->doc->malformed = 1;
        return;
    }
    next_ctx = enter_obj_ctx(scan, key);
    scan->depth += 1u;
    scan->ctx[scan->depth] = next_ctx;
}

static void handle_begin_arr(tg_scan *scan) {
    uint8_t key = scan->pending_key;
    scan->pending_key = TG_KEY_NONE;
    if (scan->depth == 0 || key != TG_KEY_NONE) {
        if (key == TG_KEY_RESULT && scan->doc->result_kind == TG_RES_ABSENT) {
            scan->doc->result_kind = TG_RES_OTHER;
        } else {
            scan->doc->malformed = 1;
        }
    }
    if (scan->depth + 1u >= TG_JSON_DEPTH_MAX) {
        scan->doc->malformed = 1;
        return;
    }
    scan->depth += 1u;
    scan->ctx[scan->depth] = TG_CTX_SKIP;
}

static void handle_token(tg_scan *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ) handle_begin_obj(scan);
    else if (tok->kind == JP_BEGIN_ARR) handle_begin_arr(scan);
    else if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (scan->depth == 0) scan->doc->malformed = 1;
        else scan->depth -= 1u;
        scan->pending_key = TG_KEY_NONE;
    } else if (tok->kind == JP_KEY) {
        scan->pending_key = tok->overlong ? TG_KEY_NONE : key_for_ctx(scan->ctx[scan->depth], tok->text);
    } else {
        handle_scalar(scan, tok);
    }
}

static bool scan_loop(jpull_t *parser, tg_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            scan->doc->malformed = 1;
            return false;
        }
        handle_token(scan, &tok);
        if (scan->doc->malformed != 0) return false;
    }
}

bool telegram_parse_json(const telegram_parse_input *input, telegram_json_doc *doc) {
    jpull_t parser;
    jpull_limits_t limits = {JPULL_MAX_DEPTH, SIZE_MAX, true};
    tg_scan scan;
    memset(doc, 0, sizeof *doc);
    memset(&scan, 0, sizeof scan);
    scan.doc = doc;
    if (input->body.ptr == NULL || input->body.len == 0 || input->scratch == NULL) return false;
    if (!jpull_init(&parser, input->scratch, input->scratch_cap, &limits)) return false;
    if (!jpull_feed(&parser, input->body, true)) return false;
    if (!scan_loop(&parser, &scan)) return false;
    return scan.depth == 0 && doc->ok_state != 0;
}

typedef struct tg_id_part {
    char buf[21];
    uint8_t len;
} tg_id_part;

static uint8_t fmt_i64(int64_t value, char out[21]) {
    static const char digits[] = "0123456789";
    char rev[21];
    uint8_t count = 0;
    bool neg = value < 0;
    uint64_t mag = value == INT64_MIN ? (uint64_t)INT64_MAX + 1u : (neg ? (uint64_t)(-value) : (uint64_t)value);
    do {
        rev[count] = digits[mag % 10u];
        count += 1u;
        mag /= 10u;
    } while (mag > 0);
    if (neg) { rev[count] = '-'; count += 1u; }
    for (uint8_t pos = 0; pos < count; pos++) out[pos] = rev[count - 1u - pos];
    return count;
}

static uint8_t write_combined(const tg_id_part *chat_part, const tg_id_part *msg_part,
                              char out[CHANNELS_DONE_REMOTE_ID_MAX]) {
    size_t total = (size_t)chat_part->len + 1u + (size_t)msg_part->len;
    if (total > CHANNELS_DONE_REMOTE_ID_MAX) return 0u;
    memcpy(out, chat_part->buf, chat_part->len);
    out[chat_part->len] = ':';
    memcpy(out + chat_part->len + 1u, msg_part->buf, msg_part->len);
    return chat_part->len + 1u + msg_part->len;
}

void telegram_parse_format_remote(const telegram_json_doc *doc, char out[CHANNELS_DONE_REMOTE_ID_MAX],
                                  uint8_t *out_len) {
    tg_id_part chat_part;
    tg_id_part msg_part;
    uint8_t combined_len;
    msg_part.len = fmt_i64((int64_t)doc->message_id, msg_part.buf);
    memset(out, 0, CHANNELS_DONE_REMOTE_ID_MAX);
    *out_len = 0;
    if (doc->has_chat_id != 0) {
        chat_part.len = fmt_i64(doc->chat_id, chat_part.buf);
        combined_len = write_combined(&chat_part, &msg_part, out);
        if (combined_len > 0) {
            *out_len = combined_len;
            return;
        }
    }
    if (msg_part.len <= CHANNELS_DONE_REMOTE_ID_MAX) {
        memcpy(out, msg_part.buf, msg_part.len);
        *out_len = msg_part.len;
    }
}
