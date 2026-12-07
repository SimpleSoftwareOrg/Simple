#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { ESCAPE_ROOM = 8, NIBBLE = 4, LOW_NIBBLE = 15, BLANKS = 4, FILLERS = 8, EXTRAS = 7 };

static const char blanks[BLANKS] = {' ', '\n', '\t', '\r'};
static const char hex_digits[] = "0123456789abcdef";
static const char *const fillers[FILLERS] = {"0", "null", "[]", "{}", "\"x\"", "{\"x\":1}", "true", "[{}]"};
static const char *const extra_keys[EXTRAS] = {"ErrorText", "isAuthorization", "Name", "x", "currencyCode", "Extra",
                                               "TransactionTypeId"};
static const char *const extra_values[EXTRAS] = {"{\"a\":[1,{\"b\":null}],\"c\":\"}\"}", "[[],[{}],\"]\"]",
                                                 "\"\\\"\\\\\\/\"", "-0.0", "1E+2", "{\"TransactionTypeId\":5}",
                                                 "\"Amount\""};

static char doc_room[VIVA_FUZZ_DOC_ROOM];
static uint32_t doc_used;

uint8_t viva_fuzz_byte(viva_fuzz_bytes *bytes) {
    if (bytes->offset < bytes->size) return bytes->data[bytes->offset++];
    bytes->spill ^= bytes->spill << 13u;
    bytes->spill ^= bytes->spill >> 17u;
    bytes->spill ^= bytes->spill << 5u;
    return (uint8_t)(bytes->spill >> 24u);
}

uint8_t viva_fuzz_mode(viva_fuzz_bytes *bytes) {
    uint8_t mode = viva_fuzz_byte(bytes);
    bytes->salt++;
    return bytes->tame ? (uint8_t)(mode & 0x7Fu) : mode;
}

uint32_t viva_fuzz_u32(viva_fuzz_bytes *bytes) {
    uint32_t value = 0;
    for (uint32_t place = 0; place < 4u; place++) value |= (uint32_t)viva_fuzz_byte(bytes) << (8u * place);
    return value;
}

uint64_t viva_fuzz_u64(viva_fuzz_bytes *bytes) {
    uint64_t low = viva_fuzz_u32(bytes);
    uint64_t high = viva_fuzz_u32(bytes);
    return low | high << 32u;
}

void viva_fuzz_value_bytes(viva_fuzz_value *value, const char *text, size_t len) {
    size_t room = sizeof value->text - value->len;
    size_t taken = len < room ? len : room;
    memcpy(value->text + value->len, text, taken);
    value->len += taken;
}

void viva_fuzz_value_put(viva_fuzz_value *value, const char *text) {
    viva_fuzz_value_bytes(value, text, strlen(text));
}

void viva_fuzz_value_unsigned(viva_fuzz_value *value, uint64_t number) {
    char digits[24];
    size_t count = 0;
    uint64_t left = number;
    do {
        digits[sizeof digits - 1u - count] = hex_digits[left % 10u];
        left /= 10u;
        count++;
    } while (left > 0);
    viva_fuzz_value_bytes(value, digits + sizeof digits - count, count);
}

void viva_fuzz_value_filler(viva_fuzz_value *value, uint8_t pick) {
    viva_fuzz_value_put(value, fillers[pick % FILLERS]);
}

static void put_unicode(viva_fuzz_value *value, uint32_t code) {
    char escape[ESCAPE_ROOM] = {'\\', 'u', '0', '0', '0', '0'};
    for (uint32_t place = 0; place < 4u; place++) escape[5u - place] = hex_digits[(code >> (NIBBLE * place)) & LOW_NIBBLE];
    viva_fuzz_value_bytes(value, escape, 6);
}

static size_t sequence_length(unsigned char lead) {
    if (lead >= 0xF0u) return 4;
    if (lead >= 0xE0u) return 3;
    return lead >= 0xC0u ? 2u : 1u;
}

static uint32_t code_point(const unsigned char *text, size_t length) {
    static const uint32_t masks[5] = {0, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    uint32_t code = text[0] & masks[length];
    for (size_t place = 1; place < length; place++) code = code << 6u | (text[place] & 0x3Fu);
    return code;
}

static void put_escaped_code(viva_fuzz_value *value, uint32_t code) {
    if (code < 0x10000u) {
        put_unicode(value, code);
        return;
    }
    put_unicode(value, 0xD800u + ((code - 0x10000u) >> 10u));
    put_unicode(value, 0xDC00u + ((code - 0x10000u) & 0x3FFu));
}

static void put_plain(viva_fuzz_value *value, unsigned char byte, uint32_t choice) {
    static const char shorts[] = "\"\\/\b\f\n\r\t";
    static const char letters[] = "\"\\/bfnrt";
    const char *found = byte == 0 ? NULL : strchr(shorts, byte);
    char pair[2] = {'\\', 0};
    if (found != NULL && (choice & 1u) == 0) {
        pair[1] = letters[found - shorts];
        viva_fuzz_value_bytes(value, pair, 2);
    } else if (byte < 0x20u || byte == '"' || byte == '\\' || (choice & 6u) == 6u) {
        put_unicode(value, byte);
    } else {
        viva_fuzz_value_bytes(value, (const char *)&byte, 1);
    }
}

static uint32_t next_choice(uint32_t *seed) {
    *seed ^= *seed << 13u;
    *seed ^= *seed >> 17u;
    *seed ^= *seed << 5u;
    return *seed;
}

void viva_fuzz_value_string(viva_fuzz_bytes *bytes, viva_fuzz_value *value, const char *decoded, size_t len) {
    const unsigned char *text = (const unsigned char *)decoded;
    uint8_t mode = viva_fuzz_byte(bytes);
    uint32_t seed = 0x9E3779B9u ^ mode;
    viva_fuzz_value_put(value, "\"");
    for (size_t place = 0; place < len;) {
        size_t length = sequence_length(text[place]);
        uint32_t choice = mode == 0 ? 0u : next_choice(&seed);
        if (length == 1u) put_plain(value, text[place], choice);
        else if ((choice & 3u) == 3u) put_escaped_code(value, code_point(text + place, length));
        else viva_fuzz_value_bytes(value, decoded + place, length);
        place += length;
    }
    viva_fuzz_value_put(value, "\"");
}

void viva_fuzz_row_add(viva_fuzz_row *row, const char *key, const viva_fuzz_value *value) {
    if (row->count >= VIVA_FUZZ_MEMBERS_MAX) return;
    row->members[row->count].key = key;
    row->members[row->count].value = *value;
    row->count++;
}

void viva_fuzz_row_extra(viva_fuzz_bytes *bytes, viva_fuzz_row *row) {
    uint8_t pick = viva_fuzz_byte(bytes);
    viva_fuzz_value value = {.len = 0, .overlong = (pick & 0xF0u) == 0xF0u};
    viva_fuzz_value_put(&value, extra_values[(pick >> 4) % EXTRAS]);
    viva_fuzz_row_add(row, extra_keys[pick % EXTRAS], &value);
}

void viva_fuzz_row_shuffle(viva_fuzz_bytes *bytes, viva_fuzz_row *row) {
    static viva_fuzz_member held;
    for (uint32_t place = row->count; place > 1u; place--) {
        uint32_t other = viva_fuzz_byte(bytes) % place;
        held = row->members[place - 1u];
        row->members[place - 1u] = row->members[other];
        row->members[other] = held;
    }
}

void viva_fuzz_row_last(viva_fuzz_row *row, const char *key) {
    static viva_fuzz_member held;
    for (uint32_t place = 0; place + 1u < row->count; place++) {
        if (strcmp(row->members[place].key, key) != 0) continue;
        held = row->members[place];
        row->members[place] = row->members[row->count - 1u];
        row->members[row->count - 1u] = held;
        return;
    }
}

void viva_fuzz_value_object(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_row *row) {
    viva_fuzz_row_shuffle(bytes, row);
    viva_fuzz_value_put(value, "{");
    for (uint32_t place = 0; place < row->count; place++) {
        if (place > 0) viva_fuzz_value_put(value, (viva_fuzz_byte(bytes) & 1u) != 0 ? " , " : ",");
        viva_fuzz_value_string(bytes, value, row->members[place].key, strlen(row->members[place].key));
        viva_fuzz_value_put(value, ":");
        viva_fuzz_value_bytes(value, row->members[place].value.text, row->members[place].value.len);
    }
    viva_fuzz_value_put(value, "}");
}

void viva_fuzz_doc_reset(void) {
    doc_used = 0;
}

void viva_fuzz_doc_bytes(const char *text, size_t len) {
    size_t room = sizeof doc_room - doc_used;
    size_t taken = len < room ? len : room;
    memmove(doc_room + doc_used, text, taken);
    doc_used += (uint32_t)taken;
}

void viva_fuzz_doc_put(const char *text) {
    viva_fuzz_doc_bytes(text, strlen(text));
}

void viva_fuzz_doc_copy(uint32_t from, uint32_t length) {
    viva_fuzz_doc_bytes(doc_room + from, length);
}

void viva_fuzz_doc_cut(uint32_t length) {
    if (length < doc_used) doc_used = length;
}

void viva_fuzz_doc_blank(viva_fuzz_bytes *bytes) {
    uint8_t pick = viva_fuzz_byte(bytes);
    uint32_t count = (pick & 0xC0u) == 0xC0u ? 1u + (pick & 3u) : 0u;
    for (uint32_t place = 0; place < count; place++) viva_fuzz_doc_bytes(&blanks[(pick >> (2u + place)) & 3u], 1);
}

void viva_fuzz_doc_key(viva_fuzz_bytes *bytes, const char *key) {
    static viva_fuzz_value value;
    value.len = 0;
    viva_fuzz_value_string(bytes, &value, key, strlen(key));
    viva_fuzz_doc_bytes(value.text, value.len);
    viva_fuzz_doc_blank(bytes);
    viva_fuzz_doc_put(":");
    viva_fuzz_doc_blank(bytes);
}

void viva_fuzz_doc_value(const viva_fuzz_value *value) {
    if (!value->overlong) {
        viva_fuzz_doc_bytes(value->text, value->len);
        return;
    }
    viva_fuzz_doc_put("\"");
    if (doc_used + VIVA_FUZZ_OVERLONG_BYTES <= sizeof doc_room) {
        memset(doc_room + doc_used, 'a', VIVA_FUZZ_OVERLONG_BYTES);
        doc_used += VIVA_FUZZ_OVERLONG_BYTES;
    }
    viva_fuzz_doc_put("\"");
}

void viva_fuzz_doc_row(viva_fuzz_bytes *bytes, const viva_fuzz_row *row) {
    viva_fuzz_doc_put("{");
    for (uint32_t place = 0; place < row->count; place++) {
        viva_fuzz_doc_blank(bytes);
        if (place > 0) viva_fuzz_doc_put(",");
        viva_fuzz_doc_blank(bytes);
        viva_fuzz_doc_key(bytes, row->members[place].key);
        viva_fuzz_doc_value(&row->members[place].value);
    }
    viva_fuzz_doc_blank(bytes);
    viva_fuzz_doc_put("}");
}

uint32_t viva_fuzz_doc_used(void) {
    return doc_used;
}

core_str_t viva_fuzz_doc_body(void) {
    return (core_str_t){doc_room, doc_used};
}
