#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/said/src/said_event.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"

enum { SAID_LATER_BITS = 0xC0, SAID_LATER_MARK = 0x80 };

static const json_value_t *member(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static bool is_word(const json_value_t *value, const char *word) {
    core_str_t text = {NULL, 0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(word));
}

static size_t clip(core_str_t text, size_t most) {
    size_t len = most;
    if (text.len <= most) return text.len;
    while (len > 0u && ((unsigned char)text.ptr[len] & SAID_LATER_BITS) == SAID_LATER_MARK) len--;
    return len;
}

static bool is_hidden(const said_work *work, core_str_t text) {
    return scan_holds(work->key, (const unsigned char *)text.ptr, text.len);
}

static void take_message(said_work *work, const json_value_t *part) {
    core_str_t text = {NULL, 0};
    said_facts *facts = &work->facts;
    if (!json_get_str(member(part, "text"), &text)) {
        said_lose_line(work);
        return;
    }
    facts->message = is_hidden(work, text) ? SAID_MESSAGE_HIDDEN : SAID_MESSAGE;
    facts->message_bytes = 0;
    facts->message_shown = 0;
    if (facts->message == SAID_MESSAGE_HIDDEN) return;
    facts->message_bytes = text.len & UINT32_MAX;
    facts->message_shown = clip(text, sizeof work->message) & UINT32_MAX;
    if (facts->message_shown > 0u) memcpy(work->message, text.ptr, facts->message_shown);
}

static int32_t code_of(int64_t code) {
    int32_t size = (code < 0 ? -code : code) & INT32_MAX;
    return code < 0 ? -size : size;
}

static void take_ending(said_command *command, const json_value_t *state) {
    const json_value_t *exit_code = member(member(member(state, "metadata"), "metadata"), "exit");
    int64_t code = 0;
    command->ending = is_word(member(state, "status"), "error") ? SAID_FAILED : SAID_NO_EXIT;
    if (json_type(exit_code) == JSON_NONE) exit_code = member(member(state, "metadata"), "exit");
    if (!json_get_i64(exit_code, &code) || code < -INT32_MAX || code > INT32_MAX) return;
    command->ending = SAID_EXITED;
    command->code = code_of(code);
}

static void take_time(said_command *command, const json_value_t *state) {
    const json_value_t *time = member(state, "time");
    uint64_t start = 0;
    uint64_t end = 0;
    command->millis = UINT32_MAX;
    if (!json_get_u64(member(time, "start"), &start) || !json_get_u64(member(time, "end"), &end)) return;
    if (end >= start && end - start < UINT32_MAX) command->millis = (end - start) & UINT32_MAX;
}

static void take_command(said_work *work, const json_value_t *state) {
    said_kept *kept = &work->kept[work->facts.commands % SAID_COMMANDS_MAX];
    core_str_t text = {NULL, 0};
    if (!json_get_str(member(member(state, "input"), "command"), &text)) {
        said_lose_line(work);
        return;
    }
    memset(kept, 0, sizeof *kept);
    take_ending(&kept->facts, state);
    take_time(&kept->facts, state);
    work->facts.commands++;
    if (said_failed(&kept->facts)) work->facts.failed++;
    kept->facts.hidden = is_hidden(work, text);
    if (kept->facts.hidden == 1u) return;
    kept->facts.bytes = text.len & UINT32_MAX;
    kept->facts.shown = clip(text, sizeof kept->text) & UINT16_MAX;
    if (kept->facts.shown > 0u) memcpy(kept->text, text.ptr, kept->facts.shown);
}

static void take_event(said_work *work, const json_value_t *root) {
    const json_value_t *kind = member(root, "type");
    const json_value_t *part = member(root, "part");
    const json_value_t *tool = member(part, "tool");
    if (json_type(kind) != JSON_STRING) {
        said_lose_line(work);
        return;
    }
    if (is_word(kind, "text")) take_message(work, part);
    if (is_word(kind, "tool_use") && (is_word(tool, "shell") || is_word(tool, "bash"))) take_command(work, member(part, "state"));
}

void said_take_line(said_work *work, core_str_t line) {
    const json_value_t *root = NULL;
    size_t bad = 0;
    core_arena_t arena;
    if (line.len == 0u) return;
    if (!core_arena_init(&arena, work->arena, sizeof work->arena) || json_parse(&arena, line, NULL, &root, &bad) != JSON_OK) {
        said_lose_line(work);
        return;
    }
    take_event(work, root);
}
