#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/said/src/said_event.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"

enum { SAID_LATER_BITS = 0xC0, SAID_LATER_MARK = 0x80, SAID_EXIT_LINES = 5, SAID_MS_PER_SEC = 1000, SAID_FRAC_TOP = 100 };

static const json_value_t *member(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static bool is_word(const json_value_t *value, const char *word) {
    core_str_t text = {NULL, 0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(word));
}

static bool is_either(const json_value_t *value, const char *first, const char *second) {
    return is_word(value, first) || is_word(value, second);
}

static size_t clip(core_str_t text, size_t most) {
    size_t len = most;
    if (text.len <= most) return text.len;
    while (len > 0u && ((unsigned char)text.ptr[len] & SAID_LATER_BITS) == SAID_LATER_MARK) len--;
    return len;
}

static bool is_hidden(const said_work *work, core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    if (work->tokens != NULL) return scan_tokens_hold(work->tokens, bytes, text.len);
    return scan_holds(work->key, bytes, text.len);
}

static void save_message(said_work *work, core_str_t text) {
    said_facts *facts = &work->facts;
    facts->message = is_hidden(work, text) ? SAID_MESSAGE_HIDDEN : SAID_MESSAGE;
    facts->message_bytes = 0;
    facts->message_shown = 0;
    if (facts->message == SAID_MESSAGE_HIDDEN) return;
    facts->message_bytes = text.len & UINT32_MAX;
    facts->message_shown = clip(text, sizeof work->message) & UINT32_MAX;
    if (facts->message_shown > 0u) memcpy(work->message, text.ptr, facts->message_shown);
}

void said_finish_message(said_work *work) {
    core_str_t joined = {work->part, work->part_used};
    if (!work->part_open || work->part_lost || work->part_used == 0u) return;
    save_message(work, joined);
}

static void take_message(said_work *work, const json_value_t *part) {
    core_str_t text = {NULL, 0};
    if (!json_get_str(member(part, "text"), &text)) {
        said_lose_line(work);
        return;
    }
    work->part_open = false;
    work->part_lost = false;
    work->part_used = 0;
    save_message(work, text);
}

static void take_agy_delta(said_work *work, uint64_t step, const json_value_t *update) {
    core_str_t delta = {NULL, 0};
    if (!json_get_str(member(update, "text_delta"), &delta) || delta.len == 0u) return;
    if (!work->part_open || work->part_step != step) {
        work->part_open = true;
        work->part_step = step;
        work->part_used = 0;
        work->part_lost = false;
    }
    if (work->part_lost) return;
    if (delta.len > sizeof work->part - work->part_used) {
        said_lose_line(work);
        return;
    }
    memcpy(work->part + work->part_used, delta.ptr, delta.len);
    work->part_used += delta.len & UINT32_MAX;
}

static int32_t code_of(int64_t code) {
    int32_t size = (code < 0 ? -code : code) & INT32_MAX;
    return code < 0 ? -size : size;
}

static bool read_bounded_uint(core_str_t text, uint64_t limit, uint64_t *out) {
    uint64_t sum = 0;
    if (text.len == 0u) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < '0' || byte > '9') return false;
        sum = sum * 10u + (uint64_t)(byte - '0');
        if (sum > limit) return false;
    }
    *out = sum;
    return true;
}

static bool parse_frac_millis(core_str_t frac, uint32_t *out) {
    uint32_t scale = SAID_FRAC_TOP;
    uint32_t sum = 0;
    if (frac.len == 0u) return false;
    for (size_t index = 0; index < frac.len; index++) {
        unsigned char byte = (unsigned char)frac.ptr[index];
        if (byte < '0' || byte > '9') return false;
        sum += (uint32_t)(byte - '0') * scale;
        scale /= 10u;
    }
    *out = sum;
    return true;
}

static bool parse_exit_number(core_str_t tail, int32_t *out) {
    bool neg = false;
    uint64_t mag = 0;
    if (tail.len < 2u || tail.ptr[tail.len - 1u] != '.') return false;
    tail.len--;
    if (tail.ptr[0] == '-') {
        neg = true;
        tail = (core_str_t){tail.ptr + 1u, tail.len - 1u};
    }
    if (!read_bounded_uint(tail, (uint64_t)INT32_MAX, &mag)) return false;
    *out = code_of(neg ? -(int64_t)mag : (int64_t)mag);
    return true;
}

static uint32_t parse_seconds(const json_value_t *value) {
    core_str_t raw = {NULL, 0};
    core_str_t whole_text = {NULL, 0};
    core_str_t frac_text = {NULL, 0};
    uint64_t whole = 0;
    uint32_t frac = 0;
    bool has_dot;
    if (!json_number_text(value, &raw)) return UINT32_MAX;
    has_dot = core_str_split_once(raw, core_str_from_cstr("."), &whole_text, &frac_text);
    if (!read_bounded_uint(whole_text, UINT32_MAX / SAID_MS_PER_SEC, &whole)) return UINT32_MAX;
    if (has_dot && !parse_frac_millis(frac_text, &frac)) return UINT32_MAX;
    if (whole * SAID_MS_PER_SEC + frac >= UINT32_MAX) return UINT32_MAX;
    return (whole * SAID_MS_PER_SEC + frac) & UINT32_MAX;
}

static bool match_exit_line(said_command *command, core_str_t row) {
    static const char exited[] = "Command exited with code ";
    static const char stopped[] = "Command was terminated";
    if (core_str_starts_with(row, core_str_from_cstr(stopped))) {
        command->ending = SAID_FAILED;
        return true;
    }
    if (!core_str_starts_with(row, core_str_from_cstr(exited))) return false;
    if (!parse_exit_number((core_str_t){row.ptr + sizeof exited - 1u, row.len - (sizeof exited - 1u)}, &command->code)) return false;
    command->ending = SAID_EXITED;
    return true;
}

static void take_agy_ending(said_command *command, const json_value_t *out_val) {
    static const char printed[] = "Command output:";
    core_str_t rest = {NULL, 0};
    core_str_t row = {NULL, 0};
    if (!json_get_str(out_val, &rest)) return;
    for (size_t seen = 0; seen < SAID_EXIT_LINES && rest.len > 0u; seen++) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &row, &rest)) rest = (core_str_t){NULL, 0};
        if (core_str_eq(row, core_str_from_cstr(printed)) || match_exit_line(command, row)) return;
    }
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

static void store_command(said_work *work, const json_value_t *cmd_val, said_command info) {
    said_kept *kept = &work->kept[work->facts.commands % SAID_COMMANDS_MAX];
    core_str_t text = {NULL, 0};
    if (!json_get_str(cmd_val, &text)) {
        said_lose_line(work);
        return;
    }
    memset(kept, 0, sizeof *kept);
    kept->facts = info;
    work->facts.commands++;
    if (said_failed(&kept->facts)) work->facts.failed++;
    kept->facts.hidden = is_hidden(work, text);
    if (kept->facts.hidden == 1u) return;
    kept->facts.bytes = text.len & UINT32_MAX;
    kept->facts.shown = clip(text, sizeof kept->text) & UINT16_MAX;
    if (kept->facts.shown > 0u) memcpy(kept->text, text.ptr, kept->facts.shown);
}

static void take_command(said_work *work, const json_value_t *state) {
    said_command info = {0};
    take_ending(&info, state);
    take_time(&info, state);
    store_command(work, member(member(state, "input"), "command"), info);
}

static void take_agy_command(said_work *work, const json_value_t *update, const json_value_t *state) {
    const json_value_t *tool_info = member(update, "tool_info");
    said_command info = {0};
    info.millis = parse_seconds(member(update, "duration_seconds"));
    info.ending = is_word(state, "ERROR") ? SAID_FAILED : SAID_NO_EXIT;
    if (is_word(state, "DONE")) take_agy_ending(&info, member(tool_info, "output"));
    store_command(work, member(member(tool_info, "parameters"), "CommandLine"), info);
}

static void take_agy_step(said_work *work, const json_value_t *update) {
    uint64_t step = 0;
    const json_value_t *kind = member(update, "step_type");
    const json_value_t *state = member(update, "state");
    if (json_type(update) != JSON_OBJECT || !json_get_u64(member(update, "step_index"), &step)) {
        said_lose_line(work);
        return;
    }
    if (is_word(kind, "agent_response") && is_either(state, "ACTIVE", "DONE")) {
        take_agy_delta(work, step, update);
        return;
    }
    if (!is_word(kind, "tool") || !is_word(member(update, "tool_name"), "run_command")) return;
    if (is_either(state, "DONE", "ERROR")) take_agy_command(work, update, state);
}

static void take_event(said_work *work, const json_value_t *root) {
    const json_value_t *event = member(root, "event");
    const json_value_t *kind = member(root, "type");
    const json_value_t *part = member(root, "part");
    const json_value_t *tool = member(part, "tool");
    if (json_type(event) == JSON_STRING) {
        if (is_word(event, "step_update")) take_agy_step(work, member(root, "step_update"));
        return;
    }
    if (json_type(kind) != JSON_STRING) {
        said_lose_line(work);
        return;
    }
    if (is_word(kind, "text")) take_message(work, part);
    if (is_word(kind, "tool_use") && is_either(tool, "shell", "bash")) take_command(work, member(part, "state"));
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
