#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/hmac/hmac.h"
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

static uint64_t screen_run_digits(core_str_t text, size_t most) {
    core_str_t digits = core_str_trim(text);
    const unsigned char *bytes = (const unsigned char *)digits.ptr;
    uint64_t value = 0;
    if (digits.len == 0u || digits.len > most) return 0;
    for (size_t index = 0; index < digits.len; index++) {
        if (bytes[index] < '0' || bytes[index] > '9') return 0;
        value = value * SCREEN_RUN_TEN + bytes[index] - '0';
    }
    return value;
}

uint32_t screen_run_number(core_str_t text) {
    uint32_t value = 0;
    return core_narrow_u32(screen_run_digits(text, SCREEN_RUN_DIGITS), &value) ? value : 0u;
}

static bool screen_run_ended(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE;
}

static uint32_t screen_run_deeper(uint32_t depth, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) return depth + 1u;
    return kind == JP_END_OBJ || kind == JP_END_ARR ? depth - 1u : depth;
}

static uint64_t screen_run_value(jpull_t *pull, size_t most) {
    jpull_tok_t token;
    jpull_kind_t kind = jpull_next(pull, &token);
    return kind == JP_STRING || kind == JP_NUMBER ? screen_run_digits(token.text, most) : 0u;
}

static bool screen_run_find(jpull_t *pull, const char *name) {
    jpull_tok_t token;
    uint32_t depth = 0;
    jpull_kind_t kind = jpull_next(pull, &token);
    while (!screen_run_ended(kind)) {
        depth = screen_run_deeper(depth, kind);
        if (kind == JP_KEY && depth == 1u && screen_run_same(token.text.ptr, token.text.len, name)) return true;
        kind = jpull_next(pull, &token);
    }
    return false;
}

static uint64_t screen_run_member(jpull_t *pull, const char *name, size_t most) {
    return screen_run_find(pull, name) ? screen_run_value(pull, most) : 0u;
}

static bool screen_run_open(a2ui_scratch_t *scratch, core_str_t context) {
    jpull_limits_t limits = jpull_limits_default();
    if (scratch == NULL || context.len == 0u) return false;
    return jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits) && jpull_feed(&scratch->pull, context, true);
}

uint32_t screen_run_issue(a2ui_scratch_t *scratch, core_str_t context) {
    uint32_t value = 0;
    if (!screen_run_open(scratch, context)) return 0;
    return core_narrow_u32(screen_run_member(&scratch->pull, "issue", SCREEN_RUN_DIGITS), &value) ? value : 0u;
}

uint64_t screen_run_id(a2ui_scratch_t *scratch, core_str_t context) {
    return screen_run_open(scratch, context) ? screen_run_member(&scratch->pull, "run", SCREEN_RUN_ID_DIGITS) : 0u;
}

static bool screen_run_limit(a2ui_scratch_t *scratch, core_str_t context, const char *name, uint32_t *value) {
    jpull_tok_t token;
    jpull_kind_t kind;
    if (!screen_run_open(scratch, context) || !screen_run_find(&scratch->pull, name)) return false;
    kind = jpull_next(&scratch->pull, &token);
    if (kind == JP_STRING && core_str_trim(token.text).len == 0u) return false;
    *value = 0;
    if ((kind == JP_STRING || kind == JP_NUMBER) && !core_narrow_u32(screen_run_digits(token.text, SCREEN_RUN_LIMIT_DIGITS), value)) *value = 0;
    return true;
}

static uint8_t screen_run_what(a2ui_scratch_t *scratch, core_str_t context) {
    uint64_t what = screen_run_open(scratch, context) ? screen_run_member(&scratch->pull, "what", SCREEN_RUN_DIGITS) : 0u;
    if (what == RUN_SHOW_SAID) return RUN_SHOW_SAID;
    return what == RUN_SHOW_NOTE ? RUN_SHOW_NOTE : RUN_SHOW_PATCH;
}

static bool screen_run_decode(screen_run_scratch *scratch, core_str_t line) {
    memset(&scratch->event, 0, sizeof scratch->event);
    return a2ui_decode_line(&scratch->wire, line, &scratch->event) && scratch->event.kind == A2UI_IN_ACTION;
}

static core_str_t screen_run_context(const a2ui_action_t *action, core_str_t line) {
    if (!action->has_context) return (core_str_t){.ptr = NULL, .len = 0};
    if (action->context.offset > line.len || action->context.len > line.len - action->context.offset) return (core_str_t){.ptr = NULL, .len = 0};
    return (core_str_t){.ptr = line.ptr + action->context.offset, .len = action->context.len};
}

bool screen_run_read(screen_run_scratch *scratch, core_str_t line, run_asked *asked) {
    core_str_t context;
    if (!screen_run_decode(scratch, line)) return false;
    *asked = (run_asked){.verb = screen_run_verb(&scratch->event), .source = RUN_SOURCE_SCREEN};
    if (asked->verb == SCREEN_RUN_NONE || asked->verb == RUN_VERB_START) return false;
    context = screen_run_context(&scratch->event.action, line);
    if (asked->verb == RUN_VERB_ISSUES || context.len == 0u) return true;
    asked->run_id = screen_run_id(&scratch->wire, context);
    return true;
}

bool screen_run_read_start(screen_run_scratch *scratch, core_str_t line, run_start_asked *asked) {
    core_str_t context;
    uint32_t minutes = 0;
    uint32_t steps = 0;
    if (!screen_run_decode(scratch, line) || screen_run_verb(&scratch->event) != RUN_VERB_START) return false;
    context = screen_run_context(&scratch->event.action, line);
    *asked = (run_start_asked){.issue = screen_run_issue(&scratch->wire, context), .source = RUN_SOURCE_SCREEN};
    if (screen_run_limit(&scratch->wire, context, "minutes", &minutes)) asked->given |= RUN_GIVEN_WALL;
    if (screen_run_limit(&scratch->wire, context, "steps", &steps)) asked->given |= RUN_GIVEN_STEPS;
    if (screen_run_open(&scratch->wire, context) && screen_run_find(&scratch->wire.pull, "listed")) asked->given |= RUN_GIVEN_LISTED;
    uint16_t narrowed = 0;
    asked->wall_limit_ms = minutes * RUN_MINUTE_MS;
    asked->steps = core_narrow_u16(steps, &narrowed) ? narrowed : 0u;
    return true;
}

static core_str_t screen_run_text(a2ui_scratch_t *scratch, core_str_t context, const char *name) {
    jpull_tok_t token = {.kind = JP_ERROR};
    if (!screen_run_open(scratch, context) || !screen_run_find(&scratch->pull, name)) return (core_str_t){NULL, 0};
    return jpull_next(&scratch->pull, &token) == JP_STRING ? token.text : (core_str_t){NULL, 0};
}

static bool screen_run_is(const a2ui_action_t *action, const char *name) {
    return screen_run_same(action->surface_id, action->surface_id_len, "run") && screen_run_same(action->name, action->name_len, name);
}

bool screen_run_read_again(screen_run_scratch *scratch, core_str_t line, run_again_asked *asked) {
    core_str_t context;
    core_str_t hash;
    core_str_t note;
    *asked = (run_again_asked){.source = RUN_SOURCE_SCREEN};
    if (!screen_run_decode(scratch, line) || !screen_run_is(&scratch->event.action, "again")) return false;
    context = screen_run_context(&scratch->event.action, line);
    asked->run_id = screen_run_id(&scratch->wire, context);
    hash = screen_run_text(&scratch->wire, context, "patch");
    if (asked->run_id == 0u || !hmac_hex_decode(hash.ptr, hash.len, asked->patch)) return false;
    note = screen_run_text(&scratch->wire, context, "note");
    if (note.ptr == NULL || note.len > sizeof scratch->note || core_str_trim(note).len == 0u) return false;
    memcpy(scratch->note, note.ptr, note.len);
    asked->note_bytes = core_at_most_u16(note.len, sizeof scratch->note);
    return true;
}

static bool screen_run_read_entry(screen_run_scratch *scratch, core_str_t context, run_show_asked *asked) {
    static const screen_run_name opens[] = {{.name = "foryou.open", .verb = RUN_SHOW_PATCH},
                                            {.name = "news.open", .verb = RUN_SHOW_PATCH},
                                            {.name = "agents.open", .verb = RUN_SHOW_LOG}};
    const a2ui_action_t *action = &scratch->event.action;
    for (size_t index = 0; index < sizeof opens / sizeof opens[0]; index++) {
        if (!screen_run_same(action->name, action->name_len, opens[index].name)) continue;
        asked->what = opens[index].verb;
        asked->run_id = screen_run_open(&scratch->wire, context) ? screen_run_member(&scratch->wire.pull, "row", SCREEN_RUN_ID_DIGITS) : 0u;
        return asked->run_id != 0u;
    }
    return false;
}

static bool screen_run_read_patch(screen_run_scratch *scratch, core_str_t context, run_show_asked *asked) {
    uint32_t part = 0;
    asked->run_id = screen_run_id(&scratch->wire, context);
    asked->what = screen_run_what(&scratch->wire, context);
    if (screen_run_open(&scratch->wire, context) &&
        core_narrow_u32(screen_run_member(&scratch->wire.pull, "part", SCREEN_RUN_DIGITS), &part)) asked->part = part;
    return true;
}

bool screen_run_read_show(screen_run_scratch *scratch, core_str_t line, run_show_asked *asked) {
    const a2ui_action_t *action = &scratch->event.action;
    core_str_t context;
    *asked = (run_show_asked){.what = RUN_SHOW_LOG};
    if (!screen_run_decode(scratch, line) || !screen_run_same(action->surface_id, action->surface_id_len, "run")) return false;
    context = screen_run_context(action, line);
    if (screen_run_same(action->name, action->name_len, "log")) {
        asked->run_id = screen_run_id(&scratch->wire, context);
        return true;
    }
    if (screen_run_same(action->name, action->name_len, "disks")) {
        asked->what = RUN_SHOW_DISK;
        return true;
    }
    if (!screen_run_same(action->name, action->name_len, "patch")) return screen_run_read_entry(scratch, context, asked);
    return screen_run_read_patch(scratch, context, asked);
}

static void send_again(ev_out *out, const run_again_asked *asked, const char *note) {
    unsigned char *tail = screen_run_emit_again(out, asked, asked->note_bytes);
    if (tail == NULL) return;
    memcpy(tail, note, asked->note_bytes);
    ev_commit(out);
}

void screen_run_on_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    screen_run_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t line = {.ptr = (const char *)tail, .len = tail_bytes};
    run_asked asked;
    run_start_asked start;
    run_show_asked show;
    run_again_asked again;
    (void)head;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail == NULL || tail_bytes != event->bytes) return;
    if (screen_run_read(scratch, line, &asked)) screen_run_emit_asked(out, &asked);
    else if (screen_run_read_start(scratch, line, &start)) screen_run_emit_start(out, &start);
    else if (screen_run_read_show(scratch, line, &show)) screen_run_emit_show(out, &show);
    else if (screen_run_read_again(scratch, line, &again)) send_again(out, &again, scratch->note);
}
