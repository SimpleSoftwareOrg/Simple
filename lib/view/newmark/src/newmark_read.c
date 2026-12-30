#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/base/core/narrow.h"
#include "lib/view/newmark/src/newmark_internal.h"

enum { READ_DIGITS = 20, READ_TEN = 10 };

typedef struct read_row {
    const char *name;
    newmark_wish wish;
    uint8_t reserved[4];
} read_row;

static const read_row read_rows[] = {
    {.name = "newmark.open", .wish = NEWMARK_OPEN},
    {.name = "newmark.close", .wish = NEWMARK_CLOSE},
    {.name = "newmark.keep", .wish = NEWMARK_KEEP},
};

static bool read_question(core_str_t text, uint64_t *question) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    uint64_t number = 0;
    if (text.len == 0 || text.len > READ_DIGITS || text.ptr[0] == '0') return false;
    for (size_t place = 0; place < text.len; place++) {
        unsigned char sign = bytes[place];
        if (sign < '0' || sign > '9') return false;
        uint32_t digit = (uint32_t)(sign - '0');
        if (number > (UINT64_MAX - digit) / READ_TEN) return false;
        number = number * READ_TEN + digit;
    }
    *question = number;
    return true;
}

static bool read_string(jpull_t *pull, const char *key, jpull_tok_t *token) {
    if (jpull_next(pull, token) != JP_KEY || !core_str_eq(token->text, core_str_from_cstr(key))) return false;
    return jpull_next(pull, token) == JP_STRING;
}

static bool read_typed(jpull_t *pull, jpull_tok_t *token, newmark_press *press) {
    if (press->wish != NEWMARK_KEEP) return true;
    if (!read_string(pull, "text", token)) return false;
    if (token->text.len == 0) return true;
    if (memchr(token->text.ptr, '\0', token->text.len) != NULL) return false;
    memmove(press->typed, token->text.ptr, token->text.len);
    if (!core_narrow_u32(token->text.len, &press->typed_bytes)) return false;
    return true;
}

static bool read_context(core_str_t context, newmark_press *press) {
    jpull_t pull;
    jpull_tok_t token;
    jpull_limits_t limits = jpull_limits_default();
    if (!jpull_init(&pull, press->typed, sizeof press->typed, &limits) || !jpull_feed(&pull, context, true)) return false;
    if (jpull_next(&pull, &token) != JP_BEGIN_OBJ || !read_string(&pull, "question", &token)) return false;
    if (!read_question(token.text, &press->question) || !read_typed(&pull, &token, press)) return false;
    return jpull_next(&pull, &token) == JP_END_OBJ && jpull_next(&pull, &token) == JP_END;
}

bool newmark_read(const a2ui_in_event_t *event, core_str_t line, newmark_press *press) {
    const a2ui_action_t *action = &event->action;
    core_str_t name = {.ptr = action->name, .len = action->name_len};
    *press = (newmark_press){0};
    if (event->kind != A2UI_IN_ACTION) return false;
    for (size_t index = 0; index < sizeof read_rows / sizeof *read_rows; index++) {
        if (core_str_eq(name, core_str_from_cstr(read_rows[index].name))) press->wish = read_rows[index].wish;
    }
    if (press->wish == NEWMARK_NO_PRESS || action->context.offset > line.len) return false;
    if (action->context.len > line.len - action->context.offset) return false;
    if (read_context((core_str_t){.ptr = line.ptr + action->context.offset, .len = action->context.len}, press)) return true;
    *press = (newmark_press){0};
    return false;
}
