#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/drv/pageline/src/pageline_internal.h"

enum {
    PAGELINE_HELLO_MARK = 1,
    PAGELINE_HELLO_HELD = 2,
    PAGELINE_ENTRY_AT = 1,
    PAGELINE_ENTRY_MARK = 2,
    PAGELINE_CTRL_LIMIT = 0x20
};

static bool pageline_is_container_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool pageline_is_container_close(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool pageline_skip_value(jpull_t *parser) {
    uint32_t depth = 0;
    for (;;) {
        jpull_tok_t token;
        jpull_kind_t kind = jpull_next(parser, &token);
        if (kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE) return false;
        if (pageline_is_container_open(kind)) {
            depth++;
        } else if (pageline_is_container_close(kind)) {
            if (depth == 0) return false;
            depth--;
        }
        if (depth == 0 && kind != JP_KEY) return true;
    }
}

static bool pageline_parse_mark_token(const jpull_tok_t *token, uint64_t *value) {
    if (token->kind != JP_STRING || token->overlong) return false;
    if (token->text.len == 0 || token->text.len > PAGELINE_MARK_BYTES) return false;
    return core_parse_u64(token->text, value);
}

static bool pageline_parse_u64_token(const jpull_tok_t *token, uint64_t *value) {
    if (token->kind != JP_NUMBER || token->overlong) return false;
    return core_parse_u64(token->text, value);
}

static bool pageline_address_valid(core_str_t address) {
    if (address.len == 0 || address.len > PAGELINE_ADDRESS_MAX || address.ptr[0] != '/') return false;
    for (size_t index = 0; index < address.len; index++) {
        unsigned char byte = (unsigned char)address.ptr[index];
        if (byte < PAGELINE_CTRL_LIMIT || byte == CORE_ASCII_DELETE) return false;
    }
    return true;
}

static bool pageline_store_page(pageline_page *pages, uint16_t *count, const pageline_page *entry) {
    for (uint16_t index = 0; index < *count; index++) {
        if (pages[index].address_len != entry->address_len) continue;
        if (memcmp(pages[index].address, entry->address, entry->address_len) == 0) {
            pages[index].since_mark = entry->since_mark;
            return true;
        }
    }
    if (*count >= PAGELINE_PAGES_MAX) return false;
    pages[*count] = *entry;
    *count = core_at_most_u16(*count + 1u, PAGELINE_PAGES_MAX);
    return true;
}

static bool pageline_parse_entry_field(jpull_t *parser, core_str_t key, pageline_page *entry, uint32_t *seen) {
    jpull_tok_t value;
    if (core_str_eq(key, core_str_from_cstr("at"))) {
        if ((*seen & PAGELINE_ENTRY_AT) != 0 || jpull_next(parser, &value) != JP_STRING || value.overlong) return false;
        if (!pageline_address_valid(value.text)) return false;
        entry->address_len = core_at_most_u8(value.text.len, PAGELINE_ADDRESS_MAX);
        memcpy(entry->address, value.text.ptr, value.text.len);
        *seen |= PAGELINE_ENTRY_AT;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("mark"))) {
        jpull_kind_t kind;
        if ((*seen & PAGELINE_ENTRY_MARK) != 0) return false;
        kind = jpull_next(parser, &value);
        if (kind != JP_STRING || !pageline_parse_mark_token(&value, &entry->since_mark)) return false;
        *seen |= PAGELINE_ENTRY_MARK;
        return true;
    }
    return pageline_skip_value(parser);
}

static bool pageline_parse_entry(jpull_t *parser, pageline_page *entry) {
    uint32_t seen = 0;
    memset(entry, 0, sizeof *entry);
    for (;;) {
        jpull_tok_t token;
        jpull_kind_t kind = jpull_next(parser, &token);
        if (kind == JP_END_OBJ) return seen == (PAGELINE_ENTRY_AT | PAGELINE_ENTRY_MARK);
        if (kind != JP_KEY) return false;
        if (token.overlong) {
            if (!pageline_skip_value(parser)) return false;
            continue;
        }
        if (!pageline_parse_entry_field(parser, token.text, entry, &seen)) return false;
    }
}

static bool pageline_parse_held(pageline *driver, pageline_message *message) {
    jpull_tok_t token;
    uint32_t items = 0;
    message->page_count = 0;
    memset(driver->temp_pages, 0, sizeof driver->temp_pages);
    if (jpull_next(&driver->parser, &token) != JP_BEGIN_ARR) return false;
    for (;;) {
        pageline_page entry;
        jpull_kind_t kind = jpull_next(&driver->parser, &token);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ || items >= PAGELINE_PAGES_MAX) return false;
        items++;
        if (!pageline_parse_entry(&driver->parser, &entry)) return false;
        if (!pageline_store_page(driver->temp_pages, &message->page_count, &entry)) return false;
    }
}

static bool pageline_parse_hello_field(pageline *driver, core_str_t key, pageline_message *message, uint32_t *seen) {
    jpull_tok_t value;
    if (core_str_eq(key, core_str_from_cstr("mark"))) {
        jpull_kind_t kind;
        if ((*seen & PAGELINE_HELLO_MARK) != 0) return false;
        kind = jpull_next(&driver->parser, &value);
        if (kind != JP_STRING || !pageline_parse_mark_token(&value, &message->hello_mark)) return false;
        message->has_hello_mark = true;
        *seen |= PAGELINE_HELLO_MARK;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("held"))) {
        if ((*seen & PAGELINE_HELLO_HELD) != 0 || !pageline_parse_held(driver, message)) return false;
        message->has_hello_held = true;
        *seen |= PAGELINE_HELLO_HELD;
        return true;
    }
    return pageline_skip_value(&driver->parser);
}

static bool pageline_parse_hello(pageline *driver, pageline_message *message) {
    jpull_tok_t token;
    uint32_t seen = 0;
    if (jpull_next(&driver->parser, &token) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&driver->parser, &token);
        if (kind == JP_END_OBJ) return (seen & PAGELINE_HELLO_MARK) != 0;
        if (kind != JP_KEY) return false;
        if (token.overlong) {
            if (!pageline_skip_value(&driver->parser)) return false;
            continue;
        }
        if (!pageline_parse_hello_field(driver, token.text, message, &seen)) return false;
    }
}

static bool pageline_read_number_field(jpull_t *parser, bool seen, uint64_t *target) {
    jpull_tok_t value;
    jpull_kind_t kind;
    if (seen) return false;
    kind = jpull_next(parser, &value);
    return kind == JP_NUMBER && pageline_parse_u64_token(&value, target);
}

static bool pageline_parse_list_number(jpull_t *parser, pageline_message *message) {
    uint64_t number = 0;
    if (!pageline_read_number_field(parser, message->list_number != 0, &number)) return false;
    return number != 0 && core_narrow_u32(number, &message->list_number);
}

static bool pageline_parse_scalar(jpull_t *parser, core_str_t key, pageline_message *message) {
    jpull_tok_t value;
    jpull_kind_t kind;
    if (core_str_eq(key, core_str_from_cstr("v"))) {
        if (!pageline_read_number_field(parser, message->has_version, &message->version)) return false;
        message->has_version = true;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("alive"))) {
        if (!pageline_read_number_field(parser, (message->parts & PAGELINE_MSG_ALIVE) != 0, &message->alive_number)) return false;
        message->parts |= PAGELINE_MSG_ALIVE;
        return true;
    }
    if ((message->parts & PAGELINE_MSG_ASK) != 0) return false;
    kind = jpull_next(parser, &value);
    if (kind != JP_TRUE && kind != JP_FALSE) return false;
    message->ask_value = kind == JP_TRUE;
    message->parts |= PAGELINE_MSG_ASK;
    return true;
}

static bool pageline_is_scalar(core_str_t key) {
    return core_str_eq(key, core_str_from_cstr("v")) || core_str_eq(key, core_str_from_cstr("alive")) || core_str_eq(key, core_str_from_cstr("ask"));
}

static bool pageline_parse_top_field(pageline *driver, core_str_t key, pageline_message *message) {
    if (core_str_eq(key, core_str_from_cstr("hello"))) {
        if ((message->parts & PAGELINE_MSG_HELLO) != 0 || !pageline_parse_hello(driver, message)) return false;
        message->parts |= PAGELINE_MSG_HELLO;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("held"))) {
        if ((message->parts & PAGELINE_MSG_HELD) != 0 || !pageline_parse_held(driver, message)) return false;
        message->parts |= PAGELINE_MSG_HELD;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("list"))) return pageline_parse_list_number(&driver->parser, message);
    if (pageline_is_scalar(key)) return pageline_parse_scalar(&driver->parser, key, message);
    return pageline_skip_value(&driver->parser);
}

static bool pageline_parse_object(pageline *driver, pageline_message *message) {
    jpull_tok_t token;
    if (jpull_next(&driver->parser, &token) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&driver->parser, &token);
        if (kind == JP_END_OBJ) return jpull_next(&driver->parser, &token) == JP_END;
        if (kind != JP_KEY) return false;
        if (token.overlong) {
            if (!pageline_skip_value(&driver->parser)) return false;
            continue;
        }
        if (!pageline_parse_top_field(driver, token.text, message)) return false;
    }
}

bool pageline_parse_message(pageline *driver, const uint8_t *bytes, size_t len, pageline_message *message) {
    jpull_limits_t limits = {.max_depth = JPULL_MAX_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    bool parsed;
    memset(message, 0, sizeof *message);
    if (bytes == NULL || len == 0 || len > sizeof driver->in_text) return false;
    memcpy(driver->in_text, bytes, len);
    if (!jpull_init(&driver->parser, driver->json_scratch, sizeof driver->json_scratch, &limits)) return false;
    if (!jpull_feed(&driver->parser, (core_str_t){driver->in_text, len}, true)) return false;
    parsed = pageline_parse_object(driver, message);
    pageline_wipe(driver->in_text, len);
    return parsed;
}
