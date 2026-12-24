#include "lib/fmt/buildask/src/buildask_fields.h"

#include <string.h>

#include "lib/base/core/parse.h"

enum { BUILDASK_FIRST_PRINTED = 0x20, BUILDASK_DELETE = 0x7f, BUILDASK_HEX_BYTES = 2 * BUILDASK_DIGEST_BYTES, BUILDASK_NIBBLE = 4, BUILDASK_HEX_DIGITS = 16 };

static const char buildask_hex[] = "0123456789abcdef";

bool buildask_digest_same(const buildask_digest *left, const buildask_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

bool buildask_digest_set(const buildask_digest *digest) {
    static const buildask_digest zeros;
    return !buildask_digest_same(digest, &zeros);
}

static bool buildask_plain(core_str_t text, const buildask_field *field) {
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        if (byte < BUILDASK_FIRST_PRINTED || byte == BUILDASK_DELETE) {
            return false;
        }
    }
    return text.len <= field->most && (text.len > 0u || field->shape == BUILDASK_AS_TEXT);
}

static bool buildask_put_digest(core_buf_t *into, const void *from) {
    buildask_digest digest;
    memcpy(&digest, from, sizeof digest);
    for (size_t place = 0; place < BUILDASK_DIGEST_BYTES; place++) {
        core_buf_put_char(into, buildask_hex[digest.bytes[place] >> BUILDASK_NIBBLE]);
        core_buf_put_char(into, buildask_hex[digest.bytes[place] % BUILDASK_HEX_DIGITS]);
    }
    return true;
}

static bool buildask_put_number(core_buf_t *into, const void *from) {
    uint64_t number;
    memcpy(&number, from, sizeof number);
    core_buf_put_u64(into, number);
    return true;
}

static bool buildask_put_word(core_buf_t *into, const void *from, const buildask_field *field) {
    uint32_t word;
    memcpy(&word, from, sizeof word);
    if (word == 0u || word > field->most) {
        return false;
    }
    core_buf_put_str(into, core_str_from_cstr(field->words[word - 1u]));
    return true;
}

static bool buildask_put_text(core_buf_t *into, const void *from, const buildask_field *field) {
    core_str_t text;
    memcpy(&text, from, sizeof text);
    core_buf_put_str(into, text);
    return buildask_plain(text, field);
}

static bool buildask_put_value(core_buf_t *into, const void *from, const buildask_field *field) {
    switch (field->shape) {
        case BUILDASK_AS_DIGEST:
            return buildask_put_digest(into, from);
        case BUILDASK_AS_NUMBER:
            return buildask_put_number(into, from);
        case BUILDASK_AS_WORD:
            return buildask_put_word(into, from, field);
        case BUILDASK_AS_NAME:
        case BUILDASK_AS_TEXT:
        default:
            return buildask_put_text(into, from, field);
    }
}

bool buildask_put(core_buf_t *into, const void *record, buildask_line line) {
    for (size_t place = 0; place < line.count; place++) {
        const buildask_field *field = &line.fields[place];
        core_buf_put_str(into, core_str_from_cstr(field->mark));
        if (!buildask_put_value(into, (const char *)record + field->offset, field)) {
            return false;
        }
        core_buf_put_char(into, field->goes_on ? ' ' : '\n');
    }
    return !core_buf_overflow(into);
}

static uint32_t buildask_nibble(char digit) {
    uint32_t value = 0;
    while (value < BUILDASK_HEX_DIGITS && buildask_hex[value] != digit) {
        value++;
    }
    return value;
}

static bool buildask_take_digest(core_str_t value, void *to) {
    buildask_digest digest;
    if (value.len != BUILDASK_HEX_BYTES) {
        return false;
    }
    for (size_t place = 0; place < BUILDASK_DIGEST_BYTES; place++) {
        uint32_t high = buildask_nibble(value.ptr[2u * place]);
        uint32_t low = buildask_nibble(value.ptr[2u * place + 1u]);
        if (high == BUILDASK_HEX_DIGITS || low == BUILDASK_HEX_DIGITS) {
            return false;
        }
        digest.bytes[place] = (high << BUILDASK_NIBBLE | low) & UINT8_MAX;
    }
    memcpy(to, &digest, sizeof digest);
    return true;
}

static bool buildask_take_number(core_str_t value, void *to) {
    uint64_t number;
    if (!core_parse_u64(value, &number) || (value.len > 1u && value.ptr[0] == '0')) {
        return false;
    }
    memcpy(to, &number, sizeof number);
    return true;
}

static bool buildask_take_word(core_str_t value, void *to, const buildask_field *field) {
    for (uint32_t word = 1; word <= field->most; word++) {
        if (core_str_eq(value, core_str_from_cstr(field->words[word - 1u]))) {
            memcpy(to, &word, sizeof word);
            return true;
        }
    }
    return false;
}

static bool buildask_take_text(core_str_t value, void *to, const buildask_field *field) {
    memcpy(to, &value, sizeof value);
    return buildask_plain(value, field);
}

static bool buildask_take_value(core_str_t value, void *to, const buildask_field *field) {
    switch (field->shape) {
        case BUILDASK_AS_DIGEST:
            return buildask_take_digest(value, to);
        case BUILDASK_AS_NUMBER:
            return buildask_take_number(value, to);
        case BUILDASK_AS_WORD:
            return buildask_take_word(value, to, field);
        case BUILDASK_AS_NAME:
        case BUILDASK_AS_TEXT:
        default:
            return buildask_take_text(value, to, field);
    }
}

bool buildask_take(core_str_t *rest, void *record, buildask_line line) {
    for (size_t place = 0; place < line.count; place++) {
        const buildask_field *field = &line.fields[place];
        core_str_t mark = core_str_from_cstr(field->mark);
        core_str_t value;
        if (!core_str_starts_with(*rest, mark)) {
            return false;
        }
        *rest = (core_str_t){rest->ptr + mark.len, rest->len - mark.len};
        if (!core_str_split_once(*rest, core_str_from_cstr(field->goes_on ? " " : "\n"), &value, rest)) {
            return false;
        }
        if (!buildask_take_value(value, (char *)record + field->offset, field)) {
            return false;
        }
    }
    return true;
}
