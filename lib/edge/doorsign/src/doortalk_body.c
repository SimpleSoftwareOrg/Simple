#include <string.h>

#include "lib/edge/doorsign/doortalk.h"
#include "lib/fmt/jpull/jpull.h"

enum { BYTE_BITS = 8, SIGN_BITS = 6, SIGN_MASK = 63, BYTE_MASK = 255, DECIMAL = 10 };

static const char signs[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static doortalk_field *field_named(const doortalk_fields *fields, core_str_t name) {
    for (size_t index = 0; index < fields->count; index++) {
        if (core_str_eq(fields->rows[index].name, name)) {
            return &fields->rows[index];
        }
    }
    return NULL;
}

static jpull_kind_t kind_of(const doortalk_field *field) {
    return field->number ? JP_NUMBER : JP_STRING;
}

static bool value_kept(doortalk_field *field, const jpull_tok_t *token, doortalk_work *work, size_t *used) {
    char *place = work->values + *used;
    if (token->text.len > sizeof work->values - *used) {
        return false;
    }
    if (token->text.len > 0) {
        memcpy(place, token->text.ptr, token->text.len);
    }
    field->value = (core_str_t){place, token->text.len};
    field->found = true;
    *used += token->text.len;
    return true;
}

static bool fields_read(jpull_t *parser, const doortalk_fields *fields, doortalk_work *work) {
    jpull_tok_t token;
    size_t used = 0;
    jpull_kind_t kind = jpull_next(parser, &token);
    while (kind == JP_KEY) {
        doortalk_field *field = field_named(fields, token.text);
        if (field == NULL || jpull_next(parser, &token) != kind_of(field) || !value_kept(field, &token, work, &used)) {
            return false;
        }
        kind = jpull_next(parser, &token);
    }
    return kind == JP_END_OBJ && jpull_next(parser, &token) == JP_END;
}

static void fields_open(const doortalk_fields *fields, doortalk_work *work) {
    for (size_t index = 0; index < fields->count; index++) {
        fields->rows[index].value = (core_str_t){work->values, 0};
        fields->rows[index].found = false;
        work->names[index] = fields->rows[index].name;
    }
}

bool doortalk_read(core_str_t body, const doortalk_fields *fields, doortalk_work *work) {
    jpull_t parser;
    jpull_tok_t token;
    jpull_schema_t schema = {.keys = work->names, .nkeys = fields->count};
    jpull_limits_t limits = {.max_depth = 1, .max_string = DOORTALK_BODY_MOST};
    if (body.ptr == NULL || body.len == 0 || body.len > DOORTALK_BODY_MOST || fields->count > DOORTALK_FIELDS_MOST) {
        return false;
    }
    fields_open(fields, work);
    if (!jpull_init(&parser, work->scratch, sizeof work->scratch, &limits) || !jpull_feed(&parser, body, true)) {
        return false;
    }
    if (jpull_next(&parser, &token) != JP_BEGIN_OBJ || !jpull_schema(&parser, &schema)) {
        return false;
    }
    return fields_read(&parser, fields, work);
}

bool doortalk_number(core_str_t text, uint64_t *number) {
    const uint8_t *digits = (const uint8_t *)text.ptr;
    uint64_t value = 0;
    *number = 0;
    if (text.len == 0 || text.len > DOORTALK_NUMBER_SIGNS || digits[0] == '0') {
        return false;
    }
    for (size_t index = 0; index < text.len; index++) {
        uint32_t digit = (uint32_t)digits[index] - '0';
        if (digit >= DECIMAL) {
            return false;
        }
        value = value * DECIMAL + digit;
    }
    if (value > INT64_MAX) {
        return false;
    }
    *number = value;
    return true;
}

bool doortalk_bytes(core_str_t text, uint8_t *bytes, size_t room, size_t *size) {
    return claims_decode(text, bytes, room, size) == CLAIMS_OK;
}

size_t doortalk_text(const uint8_t *bytes, size_t size, char *text) {
    uint32_t bits = 0;
    uint32_t held = 0;
    size_t used = 0;
    for (size_t index = 0; index < size; index++) {
        bits = ((bits & SIGN_MASK) << BYTE_BITS) | bytes[index];
        held += BYTE_BITS;
        while (held >= SIGN_BITS) {
            held -= SIGN_BITS;
            text[used] = signs[(bits >> held) & SIGN_MASK];
            used++;
        }
    }
    if (held > 0) {
        text[used] = signs[(bits << (SIGN_BITS - held)) & SIGN_MASK];
        used++;
    }
    return used;
}

void doortalk_person(uint32_t person, uint8_t bytes[DOORTALK_PERSON_BYTES]) {
    uint32_t rest = person;
    for (size_t place = DOORTALK_PERSON_BYTES; place > 0; place--) {
        bytes[place - 1] = rest & BYTE_MASK;
        rest >>= BYTE_BITS;
    }
}
