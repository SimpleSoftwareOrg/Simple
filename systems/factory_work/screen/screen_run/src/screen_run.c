#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/screen/screen_run/src/screen_run_glue.h"

enum { SCREEN_RUN_TEN = 10 };

typedef struct screen_run_name {
    const char *name;
    uint8_t verb;
    uint8_t reserved[7];
} screen_run_name;

static const screen_run_name screen_run_names[] = {
    {.name = "start", .verb = RUN_VERB_START},     {.name = "stop", .verb = RUN_VERB_STOP},
    {.name = "publish", .verb = RUN_VERB_PUBLISH}, {.name = "discard", .verb = RUN_VERB_DISCARD},
    {.name = "retry", .verb = RUN_VERB_RETRY},     {.name = "issues", .verb = RUN_VERB_ISSUES},
};

static bool screen_run_same(const char *bytes, size_t len, const char *want) {
    return len == strlen(want) && memcmp(bytes, want, len) == 0;
}

uint8_t screen_run_verb(const a2ui_in_event_t *event) {
    const a2ui_action_t *action;
    if (event == NULL || event->kind != A2UI_IN_ACTION) return SCREEN_RUN_NONE;
    action = &event->action;
    if (!screen_run_same(action->surface_id, action->surface_id_len, "run")) return SCREEN_RUN_NONE;
    for (size_t index = 0; index < sizeof screen_run_names / sizeof screen_run_names[0]; index++) {
        const screen_run_name *name = &screen_run_names[index];
        if (screen_run_same(action->name, action->name_len, name->name)) return name->verb;
    }
    return SCREEN_RUN_NONE;
}

uint32_t screen_run_number(core_str_t text) {
    core_str_t digits = core_str_trim(text);
    const unsigned char *bytes = (const unsigned char *)digits.ptr;
    uint32_t value = 0;
    if (digits.len == 0u || digits.len > SCREEN_RUN_DIGITS) return 0;
    for (size_t index = 0; index < digits.len; index++) {
        if (bytes[index] < '0' || bytes[index] > '9') return 0;
        value = value * SCREEN_RUN_TEN + bytes[index] - '0';
    }
    return value;
}

static bool screen_run_ended(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE;
}

static uint32_t screen_run_deeper(uint32_t depth, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) return depth + 1u;
    return kind == JP_END_OBJ || kind == JP_END_ARR ? depth - 1u : depth;
}

static uint32_t screen_run_value(jpull_t *pull) {
    jpull_tok_t token;
    jpull_kind_t kind = jpull_next(pull, &token);
    return kind == JP_STRING || kind == JP_NUMBER ? screen_run_number(token.text) : 0u;
}

static uint32_t screen_run_member(jpull_t *pull) {
    jpull_tok_t token;
    uint32_t depth = 0;
    jpull_kind_t kind = jpull_next(pull, &token);
    while (!screen_run_ended(kind)) {
        depth = screen_run_deeper(depth, kind);
        if (kind == JP_KEY && depth == 1u && screen_run_same(token.text.ptr, token.text.len, "issue")) return screen_run_value(pull);
        kind = jpull_next(pull, &token);
    }
    return 0;
}

uint32_t screen_run_issue(a2ui_scratch_t *scratch, core_str_t context) {
    jpull_limits_t limits = jpull_limits_default();
    if (scratch == NULL || context.len == 0u) return 0;
    if (!jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits)) return 0;
    if (!jpull_feed(&scratch->pull, context, true)) return 0;
    return screen_run_member(&scratch->pull);
}

bool screen_run_read(screen_run_scratch *scratch, core_str_t line, run_asked *asked) {
    const a2ui_action_t *action = &scratch->event.action;
    core_str_t context = {.ptr = NULL, .len = 0};
    memset(&scratch->event, 0, sizeof scratch->event);
    if (!a2ui_decode_line(&scratch->wire, line, &scratch->event)) return false;
    *asked = (run_asked){.verb = screen_run_verb(&scratch->event), .source = RUN_SOURCE_SCREEN};
    if (asked->verb == SCREEN_RUN_NONE) return false;
    if (asked->verb != RUN_VERB_START || !action->has_context) return true;
    if (action->context.offset > line.len || action->context.len > line.len - action->context.offset) return true;
    context = (core_str_t){.ptr = line.ptr + action->context.offset, .len = action->context.len};
    asked->issue = screen_run_issue(&scratch->wire, context);
    return true;
}

void screen_run_on_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    screen_run_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t line = {.ptr = (const char *)tail, .len = tail_bytes};
    run_asked asked;
    (void)head;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail == NULL || tail_bytes != event->bytes) return;
    if (screen_run_read(scratch, line, &asked)) (void)screen_run_emit_asked(out, &asked);
}
