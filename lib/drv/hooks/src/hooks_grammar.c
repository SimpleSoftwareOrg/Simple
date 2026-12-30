#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hooks/src/hooks_internal.h"

enum { HOOKS_UPPER_OFFSET = 32, HOOKS_TAB_CODE = 9, HOOKS_SPACE_CODE = 32, HOOKS_TILDE_CODE = 126, HOOKS_DELETE_CODE = 127,
       HOOKS_VERSION_BYTES = 8, HOOKS_LINE_END_BYTES = sizeof "\r\n" - 1 };

static const uint8_t HOOKS_TOKEN_SIGNS[] = "!#$%&'*+-.^_`|~";
static const uint8_t HOOKS_VERSION[] = "HTTP/1.1";
static const uint8_t HOOKS_LENGTH_NAME[] = "content-length";
static const uint8_t HOOKS_TRANSFER_NAME[] = "transfer-encoding";
static const uint8_t HOOKS_SIGNATURE_NAME[] = "x-hub-signature-256";

static uint32_t hooks_fold_upper(uint32_t code) {
    if (code >= 'A' && code <= 'Z') return code + HOOKS_UPPER_OFFSET;
    return code;
}

static bool hooks_is_token_byte(uint32_t code) {
    bool letter = hooks_fold_upper(code) >= 'a' && hooks_fold_upper(code) <= 'z';
    if ((code >= '0' && code <= '9') || letter) return true;
    for (size_t index = 0; index + 1 < sizeof HOOKS_TOKEN_SIGNS; index++) {
        if (HOOKS_TOKEN_SIGNS[index] == code) return true;
    }
    return false;
}

static bool hooks_is_value_byte(uint32_t code) {
    return code == HOOKS_TAB_CODE || (code >= HOOKS_SPACE_CODE && code <= HOOKS_TILDE_CODE) || code > HOOKS_DELETE_CODE;
}

static bool hooks_is_blank(uint32_t code) {
    return code == HOOKS_TAB_CODE || code == HOOKS_SPACE_CODE;
}

static bool hooks_bytes_equal_folded(hooks_bytes_t bytes, const uint8_t *text, size_t length) {
    if (bytes.length != length) return false;
    for (size_t index = 0; index < length; index++) {
        if (hooks_fold_upper(bytes.bytes[index]) != hooks_fold_upper(text[index])) return false;
    }
    return true;
}

static size_t hooks_token_end(hooks_bytes_t line, size_t start) {
    size_t index = start;
    while (index < line.length && hooks_is_token_byte(line.bytes[index])) index++;
    return index;
}

static size_t hooks_target_end(hooks_bytes_t line, size_t start) {
    size_t index = start;
    while (index < line.length && line.bytes[index] > HOOKS_SPACE_CODE && line.bytes[index] < HOOKS_DELETE_CODE) index++;
    return index;
}

static bool hooks_next_line(const uint8_t *bytes, size_t end, size_t *position, hooks_bytes_t *line) {
    size_t start = *position;
    size_t index = start;
    while (index + 1 < end && bytes[index] != '\r') index++;
    if (index + 1 >= end || bytes[index + 1] != '\n') return false;
    *line = (hooks_bytes_t){bytes + start, index - start};
    *position = index + HOOKS_LINE_END_BYTES;
    return true;
}

static bool hooks_parse_request_line(hooks_bytes_t line, hooks_fields_t *fields) {
    size_t method_end = hooks_token_end(line, 0);
    if (method_end == 0 || method_end >= line.length || line.bytes[method_end] != ' ') return false;
    size_t target_end = hooks_target_end(line, method_end + 1);
    if (target_end == method_end + 1 || line.length - target_end != HOOKS_VERSION_BYTES + 1) return false;
    if (line.bytes[target_end] != ' ' || memcmp(line.bytes + target_end + 1, HOOKS_VERSION, HOOKS_VERSION_BYTES) != 0) {
        return false;
    }
    fields->method = (hooks_bytes_t){line.bytes, method_end};
    fields->target = (hooks_bytes_t){line.bytes + method_end + 1, target_end - method_end - 1};
    return true;
}

static int32_t hooks_field_index(hooks_bytes_t name) {
    if (hooks_bytes_equal_folded(name, HOOKS_LENGTH_NAME, sizeof HOOKS_LENGTH_NAME - 1)) return HOOKS_FIELD_LENGTH;
    if (hooks_bytes_equal_folded(name, HOOKS_TRANSFER_NAME, sizeof HOOKS_TRANSFER_NAME - 1)) return HOOKS_FIELD_TRANSFER;
    if (hooks_bytes_equal_folded(name, HOOKS_SIGNATURE_NAME, sizeof HOOKS_SIGNATURE_NAME - 1)) return HOOKS_FIELD_SIGNATURE;
    return -1;
}

static void hooks_record_field(hooks_bytes_t name, hooks_bytes_t value, hooks_fields_t *fields) {
    int32_t index = hooks_field_index(name);
    if (index < 0) return;
    if (fields->field[index].count == 0) fields->field[index].value = value;
    fields->field[index].count++;
}

static bool hooks_parse_header_line(hooks_bytes_t line, hooks_fields_t *fields) {
    size_t name_end = hooks_token_end(line, 0);
    if (name_end == 0 || name_end >= line.length || line.bytes[name_end] != ':') return false;
    size_t start = name_end + 1;
    while (start < line.length && hooks_is_blank(line.bytes[start])) start++;
    for (size_t index = start; index < line.length; index++) {
        if (!hooks_is_value_byte(line.bytes[index])) return false;
    }
    size_t stop = line.length;
    while (stop > start && hooks_is_blank(line.bytes[stop - 1])) stop--;
    hooks_record_field((hooks_bytes_t){line.bytes, name_end}, (hooks_bytes_t){line.bytes + start, stop - start}, fields);
    return true;
}

uint16_t hooks_scan_fields(const uint8_t *bytes, size_t end, hooks_fields_t *fields) {
    size_t position = 0;
    hooks_bytes_t line;
    memset(fields, 0, sizeof *fields);
    if (!hooks_next_line(bytes, end, &position, &line) || !hooks_parse_request_line(line, fields)) {
        return HOOKS_STATUS_BAD_REQUEST;
    }
    while (position < end) {
        if (!hooks_next_line(bytes, end, &position, &line)) return HOOKS_STATUS_BAD_REQUEST;
        if (line.length == 0) return 0;
        if (!hooks_parse_header_line(line, fields)) return HOOKS_STATUS_BAD_REQUEST;
    }
    return HOOKS_STATUS_BAD_REQUEST;
}
