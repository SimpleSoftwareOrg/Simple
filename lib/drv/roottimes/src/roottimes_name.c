#include <string.h>

#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/fmt/jpull/jpull.h"

enum { BODY_BYTES = 8192, KEY_BYTES = 64, LEVEL_PARAMS = 2, LEVELS = 3 };

enum { KEY_OTHER = 0, KEY_METHOD, KEY_PARAMS, KEY_NAME, KEY_ARGUMENTS, KEY_ACTION };

typedef struct body_walk {
    root_times_asked *asked;
    uint32_t depth;
    uint32_t keys[LEVELS + 1];
} body_walk;

static const char OTHER[] = "other";
static const char CALL[] = "tools/call";
static const char *const METHODS[] = {"initialize", "notifications/initialized", "ping", "server/discover", "tools/list"};

static uint32_t key_of(core_str_t text) {
    static const char *const KEYS[] = {
        [KEY_METHOD] = "method", [KEY_PARAMS] = "params", [KEY_NAME] = "name", [KEY_ARGUMENTS] = "arguments", [KEY_ACTION] = "action",
    };
    for (uint32_t key = KEY_METHOD; key <= KEY_ACTION; key++) {
        if (core_str_eq(text, core_str_from_cstr(KEYS[key]))) return key;
    }
    return KEY_OTHER;
}

static uint8_t keep(char *room, core_str_t text) {
    uint8_t bytes = 0;
    if (text.len > ROOT_TIMES_PART_BYTES) return 0;
    while (bytes < text.len) {
        room[bytes] = text.ptr[bytes];
        bytes++;
    }
    return bytes;
}

static void take_text(body_walk *walk, core_str_t text) {
    root_times_asked *asked = walk->asked;
    uint32_t key = walk->keys[walk->depth];
    if (walk->depth == 1) {
        if (key == KEY_METHOD) asked->method_bytes = keep(asked->method, text);
        return;
    }
    if (walk->keys[1] != KEY_PARAMS) return;
    if (walk->depth == LEVEL_PARAMS && key == KEY_NAME) asked->tool_bytes = keep(asked->tool, text);
    if (walk->depth == LEVELS && walk->keys[LEVEL_PARAMS] == KEY_ARGUMENTS && key == KEY_ACTION) asked->action_bytes = keep(asked->action, text);
}

static void go_deeper(body_walk *walk) {
    walk->depth++;
    if (walk->depth <= LEVELS) walk->keys[walk->depth] = KEY_OTHER;
}

static void take_token(body_walk *walk, const jpull_tok_t *token) {
    switch (token->kind) {
    case JP_BEGIN_OBJ:
    case JP_BEGIN_ARR: go_deeper(walk); return;
    case JP_END_OBJ:
    case JP_END_ARR: walk->depth -= walk->depth > 0 ? 1u : 0u; return;
    default: break;
    }
    if (walk->depth == 0 || walk->depth > LEVELS) return;
    if (token->kind == JP_KEY) walk->keys[walk->depth] = key_of(token->text);
    if (token->kind == JP_STRING) take_text(walk, token->text);
}

static bool all_found(const root_times_asked *asked) {
    return asked->method_bytes > 0 && asked->tool_bytes > 0 && asked->action_bytes > 0;
}

void root_times_read(core_str_t body, root_times_asked *asked) {
    char room[KEY_BYTES];
    jpull_limits_t limits = jpull_limits_default();
    body_walk walk = {.asked = asked};
    core_str_t part = {body.ptr, body.len < BODY_BYTES ? body.len : BODY_BYTES};
    jpull_t reading;
    jpull_tok_t token;
    memset(asked, 0, sizeof *asked);
    limits.skip_overlong = true;
    if (!jpull_init(&reading, room, sizeof room, &limits)) return;
    if (jpull_next(&reading, &token) != JP_NEED_MORE || !jpull_feed(&reading, part, part.len == body.len)) return;
    while (!all_found(asked)) {
        jpull_kind_t kind = jpull_next(&reading, &token);
        if (kind == JP_END || kind == JP_NEED_MORE || kind == JP_ERROR) return;
        take_token(&walk, &token);
    }
}

static core_str_t text_of(const endpoints_state *table, endpoints_text text) {
    uint64_t end = (uint64_t)text.start + text.bytes;
    if (end > table->texts.used || end > sizeof table->texts.bytes) return (core_str_t){NULL, 0};
    return (core_str_t){table->texts.bytes + text.start, text.bytes};
}

static void put_action(const endpoints_state *table, const endpoints_action *action, core_buf_t *name) {
    core_buf_put_str(name, text_of(table, action->family));
    core_buf_put_str(name, core_str_from_cstr("."));
    core_buf_put_str(name, text_of(table, action->name));
}

static uint32_t action_count(const endpoints_state *table) {
    return table->menu.action_count < ENDPOINTS_ACTIONS_MAX ? table->menu.action_count : ENDPOINTS_ACTIONS_MAX;
}

static bool action_named(const endpoints_state *table, core_str_t family, core_str_t wanted, core_buf_t *name) {
    for (uint32_t index = 0; index < action_count(table); index++) {
        const endpoints_action *action = &table->menu.actions[index];
        if (action->name.bytes != wanted.len || action->family.bytes != family.len) continue;
        if (!core_str_eq(text_of(table, action->name), wanted) || !core_str_eq(text_of(table, action->family), family)) continue;
        put_action(table, action, name);
        return true;
    }
    return false;
}

static bool tool_named(const endpoints_state *table, core_str_t tool, core_buf_t *name) {
    for (uint32_t index = 0; index < action_count(table); index++) {
        const endpoints_action *action = &table->menu.actions[index];
        if (action->tool.bytes != tool.len || !core_str_eq(text_of(table, action->tool), tool)) continue;
        put_action(table, action, name);
        return true;
    }
    return false;
}

static void put_method(core_str_t method, core_buf_t *name) {
    for (size_t index = 0; index < sizeof METHODS / sizeof METHODS[0]; index++) {
        core_str_t known = core_str_from_cstr(METHODS[index]);
        if (!core_str_eq(method, known)) continue;
        core_buf_put_str(name, known);
        return;
    }
    core_buf_put_str(name, core_str_from_cstr(OTHER));
}

void root_times_name(const endpoints_state *table, const root_times_asked *asked, core_buf_t *name) {
    core_str_t method = {asked->method, asked->method_bytes};
    core_str_t tool = {asked->tool, asked->tool_bytes};
    core_str_t action = {asked->action, asked->action_bytes};
    if (!core_str_eq(method, core_str_from_cstr(CALL))) {
        put_method(method, name);
        return;
    }
    if (table != NULL && tool.len > 0 && (action_named(table, tool, action, name) || tool_named(table, tool, name))) return;
    core_buf_put_str(name, core_str_from_cstr(CALL));
}

void root_times_tap_name(const endpoints_state *table, core_str_t tap, core_buf_t *name) {
    size_t dot = 0;
    while (dot < tap.len && tap.ptr[dot] != '.') dot++;
    if (table != NULL && dot < tap.len) {
        core_str_t action = {tap.ptr + dot + 1u, tap.len - dot - 1u};
        if (action_named(table, (core_str_t){tap.ptr, dot}, action, name)) return;
    }
    core_buf_put_str(name, core_str_from_cstr(OTHER));
}
