#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_page_said/src/posting_page_said_internal.h"

enum {
    POSTING_PAGE_PUB_ID_HEX = 32
};

typedef struct posting_page_pub_writer {
    char *data;
    size_t cap;
    size_t used;
    bool overflow;
    bool is_withdrawn;
    uint8_t reserved[6];
} posting_page_pub_writer;

static bool posting_page_pub_is_hex(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool posting_page_pub_is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool posting_page_pub_starts(core_str_t text, size_t offset, const char *prefix) {
    size_t need = strlen(prefix);
    if (offset > text.len || need > text.len - offset) {
        return false;
    }
    return memcmp(text.ptr + offset, prefix, need) == 0;
}

static bool posting_page_pub_take(core_str_t text, size_t *offset, const char *prefix) {
    if (!posting_page_pub_starts(text, *offset, prefix)) {
        return false;
    }
    *offset += strlen(prefix);
    return true;
}

static bool posting_page_pub_parse_u32(core_str_t text, size_t *offset, uint32_t *out) {
    size_t pos = *offset;
    uint32_t val = 0u;
    size_t digits = 0u;
    while (pos < text.len && posting_page_pub_is_digit((unsigned char)text.ptr[pos])) {
        uint32_t digit = (unsigned char)text.ptr[pos] - (unsigned char)'0';
        if (val > (UINT32_MAX - digit) / CORE_DECIMAL_BASE) {
            return false;
        }
        val = val * CORE_DECIMAL_BASE + digit;
        pos += 1u;
        digits += 1u;
    }
    if (digits == 0u) {
        return false;
    }
    *offset = pos;
    *out = val;
    return true;
}

static bool posting_page_pub_parse_rev_ch(core_str_t line, size_t pos, uint32_t *revision, size_t *body_start) {
    uint32_t channel = 0u;
    if (!posting_page_pub_take(line, &pos, " rev=") || !posting_page_pub_parse_u32(line, &pos, revision)) {
        return false;
    }
    if (!posting_page_pub_take(line, &pos, " ch=") || !posting_page_pub_parse_u32(line, &pos, &channel)) {
        return false;
    }
    if (!posting_page_pub_take(line, &pos, " state=")) {
        return false;
    }
    *body_start = pos;
    return true;
}

static bool posting_page_pub_parse_prefix(core_str_t line, uint8_t pub_id[EDITORIAL_ID_BYTES],
                                          uint32_t *revision, size_t *body_start) {
    size_t pos = 0u;
    if (!posting_page_pub_take(line, &pos, "pub ") || line.len < pos + POSTING_PAGE_PUB_ID_HEX) {
        return false;
    }
    if (!posting_fields_parse_hex((core_str_t){line.ptr + pos, POSTING_PAGE_PUB_ID_HEX}, pub_id, EDITORIAL_ID_BYTES)) {
        return false;
    }
    return posting_page_pub_parse_rev_ch(line, pos + POSTING_PAGE_PUB_ID_HEX, revision, body_start);
}

static bool posting_page_pub_addr_eq(core_str_t body, size_t offset, core_str_t address) {
    for (size_t index = 0u; index < address.len; index++) {
        unsigned char raw = 0u;
        unsigned char expected = ' ';
        unsigned char got = 0u;
        memcpy(&raw, address.ptr + index, 1u);
        memcpy(&got, body.ptr + offset + index, 1u);
        if (!core_ascii_control(raw)) {
            expected = raw;
        }
        if (got != expected) {
            return false;
        }
    }
    return true;
}

static size_t posting_page_pub_strip_addr(core_str_t body, core_str_t address) {
    static const char label[] = " address=";
    const size_t label_len = sizeof label - 1u;
    size_t start;
    if (address.ptr == NULL || address.len == 0u) {
        return body.len;
    }
    if (address.len > body.len || label_len > body.len - address.len) {
        return body.len;
    }
    start = body.len - (label_len + address.len);
    if (!posting_page_pub_starts(body, start, label)) {
        return body.len;
    }
    return posting_page_pub_addr_eq(body, start + label_len, address) ? start : body.len;
}

static void posting_page_pub_put_byte(posting_page_pub_writer *writer, char byte) {
    unsigned char raw = 0u;
    unsigned char clean = ' ';
    memcpy(&raw, &byte, 1u);
    if (!core_ascii_control(raw)) {
        clean = raw;
    }
    if (writer->used >= writer->cap) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->data + writer->used, &clean, 1u);
    writer->used += 1u;
}

static void posting_page_pub_put_cstr(posting_page_pub_writer *writer, const char *text) {
    size_t len = strlen(text);
    for (size_t index = 0u; index < len; index++) {
        posting_page_pub_put_byte(writer, text[index]);
    }
}

static bool posting_page_pub_is_sep(unsigned char byte) {
    return byte == ' ' || byte == ',' || byte == ':' || byte == ';' ||
           byte == '.' || byte == '(' || byte == ')' || byte == '=';
}

static size_t posting_page_pub_hex_run(core_str_t body, size_t offset) {
    size_t pos = offset;
    while (pos < body.len && posting_page_pub_is_hex((unsigned char)body.ptr[pos])) {
        pos += 1u;
    }
    return pos - offset;
}

static bool posting_page_pub_skip_hex_id(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    size_t pos = *offset;
    size_t run;
    if (pos > 0u && !posting_page_pub_is_sep((unsigned char)body.ptr[pos - 1u])) {
        return false;
    }
    run = posting_page_pub_hex_run(body, pos);
    if (run == POSTING_PAGE_PUB_ID_HEX &&
        (pos + run == body.len || posting_page_pub_is_sep((unsigned char)body.ptr[pos + run]))) {
        *offset = pos + run;
        return true;
    }
    for (size_t index = 0u; index < run; index++) {
        char letter = body.ptr[pos + index];
        posting_page_pub_put_byte(writer, letter);
    }
    *offset = pos + (run > 0u ? run : 1u);
    return run > 0u;
}

static size_t posting_page_pub_token_end(core_str_t body, size_t offset) {
    size_t pos = offset;
    while (pos < body.len && body.ptr[pos] != ' ') {
        pos += 1u;
    }
    return pos;
}

static void posting_page_pub_put_words(posting_page_pub_writer *writer, core_str_t span) {
    for (size_t index = 0u; index < span.len; index++) {
        char letter = span.ptr[index];
        if (letter == '_' || letter == '=') {
            letter = ' ';
        }
        posting_page_pub_put_byte(writer, letter);
    }
}

static bool posting_page_pub_match_confirmed(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    if (posting_page_pub_take(body, offset, " confirmed=0")) {
        if (!posting_page_pub_starts(body, *offset, " note=")) {
            posting_page_pub_put_cstr(writer, ", no look has seen it online");
        }
        return true;
    }
    if (posting_page_pub_take(body, offset, " confirmed=1")) {
        posting_page_pub_put_cstr(writer, ", seen online");
        return true;
    }
    return false;
}

static bool posting_page_pub_match_tail_kv(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    if (posting_page_pub_take(body, offset, " superseded=1")) {
        posting_page_pub_put_cstr(writer, ", superseded");
        return true;
    }
    if (posting_page_pub_take(body, offset, " note=")) {
        posting_page_pub_put_cstr(writer, ", ");
        return true;
    }
    return false;
}

static bool posting_page_pub_match_kv(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    if (posting_page_pub_match_confirmed(body, offset, writer) || posting_page_pub_take(body, offset, " action=none")) {
        return true;
    }
    return posting_page_pub_match_tail_kv(body, offset, writer);
}

static bool posting_page_pub_emit_action(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    size_t pos = *offset;
    size_t end = posting_page_pub_token_end(body, pos);
    posting_page_pub_put_cstr(writer, ", next ");
    posting_page_pub_put_words(writer, (core_str_t){body.ptr + pos, end - pos});
    *offset = end;
    return true;
}

static bool posting_page_pub_emit_follow(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    size_t pos = *offset;
    size_t end = posting_page_pub_token_end(body, pos);
    core_str_t val = {body.ptr + pos, end - pos};
    if (!(writer->is_withdrawn && posting_page_eq_cstr(val, "withdrawn"))) {
        posting_page_pub_put_cstr(writer, ", ");
        posting_page_pub_put_words(writer, val);
    }
    *offset = end;
    return true;
}

static bool posting_page_pub_match_word_kv(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    if (posting_page_pub_take(body, offset, " action=")) {
        return posting_page_pub_emit_action(body, offset, writer);
    }
    if (posting_page_pub_take(body, offset, " follow=")) {
        return posting_page_pub_emit_follow(body, offset, writer);
    }
    return false;
}

static void posting_page_pub_emit_state_byte(core_str_t body, size_t *offset, posting_page_pub_writer *writer) {
    char letter = body.ptr[*offset];
    if (letter == '=' || letter == '_') {
        letter = ' ';
    }
    posting_page_pub_put_byte(writer, letter);
    *offset += 1u;
}

static void posting_page_pub_scan_body(core_str_t body, posting_page_pub_writer *writer) {
    size_t pos = 0u;
    while (pos < body.len) {
        if (posting_page_pub_match_kv(body, &pos, writer)) {
            continue;
        }
        if (posting_page_pub_match_word_kv(body, &pos, writer)) {
            continue;
        }
        if (posting_page_pub_is_hex((unsigned char)body.ptr[pos]) &&
            posting_page_pub_skip_hex_id(body, &pos, writer)) {
            continue;
        }
        posting_page_pub_emit_state_byte(body, &pos, writer);
    }
}

bool posting_page_said_place_says(core_str_t line, core_str_t address, posting_page_said_buf *dest) {
    posting_page_pub_writer writer;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t revision = 0u;
    size_t body_start = 0u;
    core_str_t body;
    if (dest == NULL || dest->data == NULL || dest->cap == 0u || line.ptr == NULL) {
        return false;
    }
    if (!posting_page_pub_parse_prefix(line, pub_id, &revision, &body_start)) {
        return false;
    }
    body = (core_str_t){line.ptr + body_start, line.len - body_start};
    body.len = posting_page_pub_strip_addr(body, address);
    writer = (posting_page_pub_writer){
        .data = dest->data, .cap = dest->cap, .is_withdrawn = posting_page_pub_starts(body, 0u, "withdrawn")};
    posting_page_pub_scan_body(body, &writer);
    dest->used = writer.used;
    return !writer.overflow && writer.used > 0u;
}

static bool posting_page_pub_is_stop(core_str_t line) {
    return posting_page_eq_cstr(line, "text:") || posting_page_eq_cstr(line, "text: none");
}

static bool posting_page_pub_record_line(core_str_t line, size_t start, size_t end,
                                         posting_page_said_pub_span *span) {
    size_t body_start = 0u;
    memset(span, 0, sizeof *span);
    if (!posting_page_pub_parse_prefix(line, span->pub_id, &span->revision, &body_start)) {
        return false;
    }
    span->start = start;
    span->end = end;
    span->valid = 1u;
    return true;
}

bool posting_page_pub_parse_head(core_str_t line, uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t *revision) {
    size_t body_start = 0u;
    return posting_page_pub_parse_prefix(line, pub_id, revision, &body_start);
}

uint32_t posting_page_said_index_pubs(const posting_view_buf *sheet, posting_page_said_pub_span *spans, uint32_t cap) {
    uint32_t found = 0u;
    size_t offset = 0u;
    if (sheet == NULL || sheet->data == NULL || spans == NULL || cap == 0u) {
        return 0u;
    }
    while (offset < sheet->used && found < cap) {
        size_t end = posting_page_line_end(sheet, offset);
        core_str_t line = {sheet->data + offset, end - offset};
        if (posting_page_pub_is_stop(line)) {
            break;
        }
        if (posting_page_pub_record_line(line, offset, end, &spans[found])) {
            found += 1u;
        }
        offset = end < sheet->used ? end + 1u : end;
    }
    return found;
}
