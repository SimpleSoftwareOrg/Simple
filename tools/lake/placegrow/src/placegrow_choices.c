#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "tools/lake/placegrow/src/placegrow_internal.h"

static const char choices_header[] = "choice\tchange\tvalue";
static const char machine_header[] = "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n";

static const char *const refuse_messages[] = {
    "none",
    "bad choice line syntax",
    "bad choice name",
    "choice name today is reserved",
    "unknown change kind",
    "unknown machine",
    "machine name already exists",
    "more than 24 machines are not allowed",
    "more than 16 choices are not allowed",
    "more than 64 change lines are not allowed",
    "bad multiplier factor",
    "multiplied machine figure exceeds limit",
};

const char *placegrow_refuse_text(placegrow_refuse reason) {
    uint32_t index = (uint32_t)reason;
    if (index >= sizeof refuse_messages / sizeof refuse_messages[0]) return refuse_messages[PLACEGROW_REFUSE_SYNTAX];
    return refuse_messages[index];
}

static uint32_t fail(placegrow_choices *choices, uint32_t line, placegrow_refuse reason) {
    choices->refuse = reason;
    return line;
}

static bool valid_name(core_str_t name) {
    if (name.len == 0 || name.len > PLACEREPLAY_NAME_BYTES) return false;
    for (size_t index = 0; index < name.len; index++) {
        if (name.ptr[index] <= ' ' || name.ptr[index] > '~') return false;
    }
    return true;
}

static uint32_t find_choice(const placegrow_choices *choices, core_str_t name) {
    for (uint32_t index = 0; index < choices->choice_count; index++) {
        if (core_str_eq(choices->names[index], name)) return index;
    }
    return choices->choice_count;
}

static uint32_t find_machine(const placereplay_machines *machines, core_str_t name) {
    for (uint32_t index = 0; index < machines->count; index++) {
        if (core_str_eq(machines->rows[index].name, name)) return index;
    }
    return machines->count;
}

static bool parse_kind(core_str_t text, placegrow_kind *kind) {
    static const char *const names[PLACEGROW_KINDS] = {"add", "memory", "processors", "disk"};
    for (uint32_t index = 0; index < PLACEGROW_KINDS; index++) {
        if (!core_str_eq(text, core_str_from_cstr(names[index]))) continue;
        *kind = (placegrow_kind)index;
        return true;
    }
    return false;
}

static bool parse_factor(core_str_t text, uint32_t *factor) {
    uint64_t parsed = 0;
    if (text.len > 1 && text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &parsed) || parsed == 0 || parsed > DEMAND_LARGEST) return false;
    *factor = parsed & UINT32_MAX;
    return true;
}

static bool scale_figure(uint32_t *figure, uint32_t factor) {
    if (*figure > DEMAND_LARGEST / factor) return false;
    *figure *= factor;
    return true;
}

static bool apply_scale(placereplay_machine *machine, placegrow_kind kind, uint32_t factor) {
    if (kind == PLACEGROW_MEMORY) return scale_figure(&machine->size.memory_kib, factor);
    if (kind == PLACEGROW_PROCESSORS) return scale_figure(&machine->size.processor_milli, factor);
    return scale_figure(&machine->size.space_kib, factor);
}

typedef struct placegrow_cursor {
    placegrow_choices *choices;
    const placereplay_machines *base;
    uint32_t line;
    uint32_t choice_index;
} placegrow_cursor;

static uint32_t ensure_choice(placegrow_cursor *cursor, core_str_t name) {
    placegrow_choices *choices = cursor->choices;
    uint32_t found = find_choice(choices, name);
    if (found < choices->choice_count) {
        cursor->choice_index = found;
        return 0;
    }
    if (choices->choice_count == PLACEGROW_CHOICES) return fail(choices, cursor->line, PLACEGROW_REFUSE_TOO_MANY_CHOICES);
    found = choices->choice_count;
    choices->names[found] = name;
    choices->built[found] = *cursor->base;
    choices->choice_count++;
    cursor->choice_index = found;
    return 0;
}

static uint32_t parse_added_machine(placegrow_choices *choices, core_str_t value, uint32_t line, placereplay_machine *added) {
    core_buf_t buf;
    size_t head_len = sizeof machine_header - 1u;
    size_t offset;
    (void)core_buf_init(&buf, choices->machine_text, sizeof choices->machine_text);
    core_buf_put(&buf, machine_header, head_len);
    core_buf_put_str(&buf, value);
    core_buf_put_char(&buf, '\n');
    if (core_buf_overflow(&buf)) return fail(choices, line, PLACEGROW_REFUSE_SYNTAX);
    if (placereplay_read_machines(core_buf_str(&buf), &choices->scratch) != 0 || choices->scratch.count != 1) {
        return fail(choices, line, PLACEGROW_REFUSE_SYNTAX);
    }
    *added = choices->scratch.rows[0];
    offset = (size_t)(added->name.ptr - (choices->machine_text + head_len));
    added->name = (core_str_t){value.ptr + offset, added->name.len};
    return 0;
}

static uint32_t take_add(placegrow_cursor *cursor, core_str_t value, placegrow_change *change) {
    placegrow_choices *choices = cursor->choices;
    placereplay_machines *target = &choices->built[cursor->choice_index];
    uint32_t error;
    if (target->count >= PLACEREPLAY_MACHINES) return fail(choices, cursor->line, PLACEGROW_REFUSE_TOO_MANY_MACHINES);
    error = parse_added_machine(choices, value, cursor->line, &change->added);
    if (error != 0) return error;
    if (find_machine(target, change->added.name) != target->count) {
        return fail(choices, cursor->line, PLACEGROW_REFUSE_DUPLICATE_MACHINE);
    }
    target->rows[target->count] = change->added;
    target->count++;
    return 0;
}

static uint32_t take_scale(placegrow_cursor *cursor, core_str_t value, placegrow_change *change) {
    placegrow_choices *choices = cursor->choices;
    placereplay_machines *target = &choices->built[cursor->choice_index];
    core_str_t machine_name;
    core_str_t factor_text;
    uint32_t machine_index;
    if (!core_str_split_once(value, core_str_from_cstr("\t"), &machine_name, &factor_text) ||
        core_str_find(factor_text, core_str_from_cstr("\t")) != CORE_NPOS) {
        return fail(choices, cursor->line, PLACEGROW_REFUSE_SYNTAX);
    }
    machine_index = find_machine(target, machine_name);
    if (machine_index == target->count) return fail(choices, cursor->line, PLACEGROW_REFUSE_UNKNOWN_MACHINE);
    if (!parse_factor(factor_text, &change->factor)) return fail(choices, cursor->line, PLACEGROW_REFUSE_FACTOR);
    if (!apply_scale(&target->rows[machine_index], change->kind, change->factor)) {
        return fail(choices, cursor->line, PLACEGROW_REFUSE_OVERFLOW);
    }
    change->machine_index = machine_index;
    return 0;
}

static uint32_t split_change_line(placegrow_cursor *cursor, core_str_t line_text, core_str_t *choice_name, core_str_t *parts) {
    core_str_t rest;
    if (cursor->choices->change_count == PLACEGROW_CHANGES) {
        return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_TOO_MANY_CHANGES);
    }
    if (!core_str_split_once(line_text, core_str_from_cstr("\t"), choice_name, &rest)) {
        return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_SYNTAX);
    }
    if (!valid_name(*choice_name)) return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_NAME);
    if (core_str_eq(*choice_name, core_str_from_cstr("today"))) {
        return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_RESERVED);
    }
    if (!core_str_split_once(rest, core_str_from_cstr("\t"), &parts[0], &parts[1])) {
        return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_SYNTAX);
    }
    return 0;
}

static uint32_t take_change_line(placegrow_cursor *cursor, core_str_t line_text) {
    core_str_t choice_name;
    core_str_t parts[2];
    placegrow_change *change;
    uint32_t error = split_change_line(cursor, line_text, &choice_name, parts);
    if (error != 0) return error;
    change = &cursor->choices->changes[cursor->choices->change_count];
    memset(change, 0, sizeof *change);
    if (!parse_kind(parts[0], &change->kind)) return fail(cursor->choices, cursor->line, PLACEGROW_REFUSE_CHANGE);
    error = ensure_choice(cursor, choice_name);
    if (error != 0) return error;
    change->choice_index = cursor->choice_index;
    error = change->kind == PLACEGROW_ADD ? take_add(cursor, parts[1], change) : take_scale(cursor, parts[1], change);
    if (error != 0) return error;
    cursor->choices->change_count++;
    return 0;
}

uint32_t placegrow_read_choices(core_str_t text, const placereplay_machines *base, placegrow_choices *choices) {
    placegrow_cursor cursor = {choices, base, 1, 0};
    core_str_t rest = text;
    core_str_t line_text;
    memset(choices, 0, sizeof *choices);
    if (base->count > PLACEREPLAY_MACHINES) return fail(choices, 1, PLACEGROW_REFUSE_TOO_MANY_MACHINES);
    if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line_text, &rest) ||
        !core_str_eq(line_text, core_str_from_cstr(choices_header))) {
        return fail(choices, 1, PLACEGROW_REFUSE_SYNTAX);
    }
    while (rest.len > 0) {
        cursor.line++;
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line_text, &rest)) {
            return fail(choices, cursor.line, PLACEGROW_REFUSE_SYNTAX);
        }
        if (take_change_line(&cursor, line_text) != 0) return cursor.line;
    }
    return 0;
}
