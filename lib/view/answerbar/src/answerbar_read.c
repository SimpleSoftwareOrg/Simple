#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/view/answerbar/src/answerbar_internal.h"

enum {
    READ_ROOM = 64,
    READ_HEX_SIGNS = 2 * SCREENASKS_NUMBER_BYTES,
    READ_SLOT = READ_HEX_SIGNS + 1,
    READ_REMARKS = READ_SLOT + 2,
    READ_MOST = READ_REMARKS + 3,
    READ_TEN = 10,
    READ_SIXTEEN = 16
};

static const char read_signs[] = "0123456789abcdef";

static bool read_digit(char sign, uint32_t base, uint32_t *value) {
    for (uint32_t index = 0; index < base; index++) {
        if (read_signs[index] != sign) continue;
        *value = index;
        return true;
    }
    return false;
}

static bool read_number(core_str_t shown, screenasks_number *number) {
    for (uint32_t index = 0; index < READ_HEX_SIGNS; index++) {
        uint32_t half = 0;
        if (!read_digit(shown.ptr[index], READ_SIXTEEN, &half)) return false;
        uint32_t whole = number->bytes[index / 2] * (uint32_t)READ_SIXTEEN + half;
        number->bytes[index / 2] = whole & UINT8_MAX;
    }
    return true;
}

static bool read_remarks(core_str_t shown, uint32_t *remarks) {
    if (shown.ptr[READ_REMARKS] == '0') return shown.len == READ_REMARKS + 1;
    for (size_t place = READ_REMARKS; place < shown.len; place++) {
        uint32_t digit = 0;
        if (!read_digit(shown.ptr[place], READ_TEN, &digit)) return false;
        *remarks = *remarks * READ_TEN + digit;
    }
    return true;
}

static bool read_shown(core_str_t shown, answerbar_press *press) {
    if (shown.len <= READ_REMARKS || shown.len > READ_MOST) return false;
    if (shown.ptr[READ_HEX_SIGNS] != '.' || shown.ptr[READ_SLOT + 1] != '.') return false;
    if (!read_digit(shown.ptr[READ_SLOT], READ_TEN, &press->slot)) return false;
    return read_number(shown, &press->number) && read_remarks(shown, &press->remarks);
}

static bool read_context(core_str_t context, answerbar_press *press) {
    char room[READ_ROOM];
    jpull_t pull;
    jpull_tok_t token;
    jpull_limits_t limits = jpull_limits_default();
    if (!jpull_init(&pull, room, sizeof room, &limits) || !jpull_feed(&pull, context, true)) return false;
    if (jpull_next(&pull, &token) != JP_BEGIN_OBJ || jpull_next(&pull, &token) != JP_KEY) return false;
    if (!core_str_eq(token.text, core_str_from_cstr("shown")) || jpull_next(&pull, &token) != JP_STRING) return false;
    if (!read_shown(token.text, press)) return false;
    return jpull_next(&pull, &token) == JP_END_OBJ && jpull_next(&pull, &token) == JP_END;
}

static bool read_source(core_str_t source, answerbar_press *press) {
    core_str_t choose = core_str_from_cstr("answerbar_choose_");
    if (press->gives) return core_str_eq(source, core_str_from_cstr("answerbar_main"));
    if (source.len != choose.len + 1 || !core_str_starts_with(source, choose)) return false;
    return source.ptr[choose.len] == read_signs[press->slot];
}

bool answerbar_read(const a2ui_in_event_t *event, core_str_t line, answerbar_press *press) {
    const a2ui_action_t *action = &event->action;
    core_str_t name = {.ptr = action->name, .len = action->name_len};
    core_str_t source = {.ptr = action->source_component_id, .len = action->source_component_id_len};
    answerbar_press found = {.gives = core_str_eq(name, core_str_from_cstr("answerbar.give"))};
    *press = (answerbar_press){0};
    if (event->kind != A2UI_IN_ACTION) return false;
    if (!found.gives && !core_str_eq(name, core_str_from_cstr("answerbar.choose"))) return false;
    if (action->context.offset > line.len || action->context.len > line.len - action->context.offset) return false;
    core_str_t context = {.ptr = line.ptr + action->context.offset, .len = action->context.len};
    if (!read_context(context, &found) || !read_source(source, &found)) return false;
    *press = found;
    return true;
}
