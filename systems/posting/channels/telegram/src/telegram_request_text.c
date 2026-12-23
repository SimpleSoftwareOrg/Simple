#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/url/url.h"
#include "systems/posting/channels/telegram/src/telegram_request_part.h"

enum {
    TELEGRAM_CHAT_DIGITS_MAX = 20,
    TELEGRAM_CHAT_USER_MAX = 32,
    TELEGRAM_MSG_DIGITS_MAX = 19,
    TELEGRAM_HTTPS_PREFIX_BYTES = 8
};

static bool is_ascii_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static bool is_user_byte(unsigned char byte) {
    bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
    bool upper = byte >= (unsigned char)'A' && byte <= (unsigned char)'Z';
    return lower || upper || is_ascii_digit(byte) || byte == (unsigned char)'_';
}

static bool all_digits_u64(core_str_t slice, uint64_t *value) {
    uint64_t acc = 0;
    if (slice.ptr == NULL || slice.len == 0 || slice.len > TELEGRAM_CHAT_DIGITS_MAX) return false;
    for (size_t pos = 0; pos < slice.len; pos++) {
        unsigned char byte = (unsigned char)slice.ptr[pos];
        uint64_t digit;
        if (!is_ascii_digit(byte)) return false;
        digit = (uint64_t)(byte - (unsigned char)'0');
        if (acc > (UINT64_MAX - digit) / 10u) return false;
        acc = acc * 10u + digit;
    }
    if (value != NULL) *value = acc;
    return true;
}

bool telegram_request_count_utf16(core_str_t text, size_t *units) {
    size_t pos = 0;
    size_t total = 0;
    if (units == NULL) return false;
    if (text.ptr == NULL && text.len > 0) return false;
    while (pos < text.len) {
        size_t seq = json_utf8_seq_len((const unsigned char *)text.ptr + pos, text.len - pos);
        if (seq == 0) return false;
        total += seq == 4u ? 2u : 1u;
        pos += seq;
    }
    *units = total;
    return true;
}

static bool valid_numeric_chat_id(core_str_t chat_id) {
    size_t start = 0;
    uint64_t parsed = 0;
    uint64_t limit = (uint64_t)INT64_MAX;
    bool negative = false;
    if (chat_id.len > 0 && chat_id.ptr[0] == '-') {
        start = 1;
        negative = true;
    }
    if (start >= chat_id.len) return false;
    if (negative) limit = (uint64_t)INT64_MAX + 1u;
    if (!all_digits_u64((core_str_t){chat_id.ptr + start, chat_id.len - start}, &parsed)) return false;
    return parsed > 0 && parsed <= limit;
}

static bool valid_username_chat_id(core_str_t chat_id) {
    size_t body_len;
    if (chat_id.len < 2 || chat_id.ptr[0] != '@') return false;
    body_len = chat_id.len - 1u;
    if (body_len > TELEGRAM_CHAT_USER_MAX) return false;
    for (size_t pos = 1; pos < chat_id.len; pos++) {
        if (!is_user_byte((unsigned char)chat_id.ptr[pos])) return false;
    }
    return true;
}

bool telegram_request_chat_id_valid(core_str_t chat_id) {
    if (chat_id.ptr == NULL || chat_id.len == 0 || chat_id.len > TELEGRAM_CHAT_ID_MAX) return false;
    if (chat_id.ptr[0] == '@') return valid_username_chat_id(chat_id);
    return valid_numeric_chat_id(chat_id);
}

bool telegram_request_photo_url_valid(core_str_t url) {
    http_url_t split;
    if (url.ptr == NULL || url.len <= TELEGRAM_HTTPS_PREFIX_BYTES || url.len > TELEGRAM_URL_MAX) return false;
    if (memcmp(url.ptr, "https://", TELEGRAM_HTTPS_PREFIX_BYTES) != 0) return false;
    return http_url_split(url, &split) == HTTP_OK;
}

static size_t last_colon(core_str_t slice) {
    size_t found = slice.len;
    for (size_t pos = 0; pos < slice.len; pos++) {
        if (slice.ptr[pos] == ':') found = pos;
    }
    return found;
}

static bool parse_positive_msg_id(core_str_t slice, uint64_t *message_id) {
    uint64_t value = 0;
    if (slice.len == 0 || slice.len > TELEGRAM_MSG_DIGITS_MAX) return false;
    if (!all_digits_u64(slice, &value) || value == 0 || value > (uint64_t)INT64_MAX) return false;
    *message_id = value;
    return true;
}

static bool names_one_chat(core_str_t stored, core_str_t chat_id) {
    if (stored.len == 0 || chat_id.len == 0) return false;
    if ((stored.ptr[0] == '@') != (chat_id.ptr[0] == '@')) return telegram_request_chat_id_valid(stored);
    return stored.len == chat_id.len && memcmp(stored.ptr, chat_id.ptr, stored.len) == 0;
}

bool telegram_request_message_id_text(core_str_t raw, core_str_t chat_id, uint64_t *message_id) {
    size_t sep;
    if (message_id == NULL || raw.ptr == NULL || raw.len == 0) return false;
    sep = last_colon(raw);
    if (sep < raw.len) {
        if (!names_one_chat((core_str_t){raw.ptr, sep}, chat_id)) return false;
        raw = (core_str_t){raw.ptr + sep + 1u, raw.len - sep - 1u};
    }
    return parse_positive_msg_id(raw, message_id);
}

bool telegram_request_message_id_of(const channels_call_arg *arg, core_str_t chat_id, uint64_t *message_id) {
    if (arg == NULL || arg->ref_bytes == 0 || arg->ref_bytes > CHANNELS_CALL_REF_MAX) return false;
    return telegram_request_message_id_text((core_str_t){arg->ref, arg->ref_bytes}, chat_id, message_id);
}
