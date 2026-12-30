#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static bool has_high_byte(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (shtext_byte(text, index) >= SHTEXT_ASCII) return true;
    }
    return false;
}

bool shtext_fits(shtext_run *run, uint32_t pattern_index) {
    const shtext_pattern *pattern = &run->call.memory->patterns[pattern_index];
    core_str_t space = run->editing.space;
    shtext_spend(run, space.len);
    if (space.len != 0 && memchr(space.ptr, '\n', space.len) != NULL) return false;
    if (pattern->program.step_count != 0 && space.len > SHTEXT_WORK / pattern->program.step_count) return false;
    if (pattern->touchy && has_high_byte(space)) return false;
    if (pattern->slashed && space.len != 0 && memchr(space.ptr, '\\', space.len) != NULL) return false;
    return shtext_valid_utf8(space);
}

static bool write_bytes(char *out, size_t *length, core_str_t text) {
    if (text.len > SHTEXT_SPACE - *length) return false;
    if (text.len != 0) memcpy(out + *length, text.ptr, text.len);
    *length += text.len;
    return true;
}

typedef struct swap_state {
    char *out;
    size_t length;
    size_t place;
    size_t last;
    uint64_t count;
    uint64_t visited_start;
    uint64_t visited_prev;
    bool replaced;
} swap_state;

static bool write_group(const shtext_run *run, size_t group, swap_state *state) {
    const linematch_memory *matcher = run->call.matcher;
    uint32_t begin = matcher->found[group * LINEMATCH_MARKS_OF_GROUP];
    uint32_t end = matcher->found[group * LINEMATCH_MARKS_OF_GROUP + 1u];
    if (begin == linematch_none || end == linematch_none) return true;
    return write_bytes(state->out, &state->length, shtext_part(run->editing.space, begin, end));
}

static bool write_escape(const shtext_run *run, uint8_t follow, swap_state *state) {
    if (follow >= '1' && follow <= '9') return write_group(run, follow - '0', state);
    if (follow == 'n') return write_bytes(state->out, &state->length, core_str_from_cstr("\n"));
    if (follow == 't') return write_bytes(state->out, &state->length, core_str_from_cstr("\t"));
    uint8_t made = follow;
    return write_bytes(state->out, &state->length, (core_str_t){(const char *)&made, 1});
}

static bool write_new(const shtext_run *run, core_str_t text, swap_state *state) {
    for (size_t index = 0; index < text.len; index++) {
        char sign = text.ptr[index];
        bool ok = true;
        if (sign == '&') {
            ok = write_group(run, 0, state);
        } else if (sign != '\\') {
            ok = write_bytes(state->out, &state->length, (core_str_t){&sign, 1});
        } else {
            index++;
            ok = write_escape(run, shtext_byte(text, index), state);
        }
        if (!ok) return false;
    }
    return true;
}

static bool swap_find(shtext_run *run, const shtext_pattern *pattern, swap_state *state) {
    linematch_memory *matcher = run->call.matcher;
    bool found = linematch_find(&pattern->program, (linematch_line){run->editing.space, state->place}, matcher);
    uint64_t visited_now = matcher->visited;
    shtext_spend(run, (size_t)((visited_now - state->visited_prev) / SHTEXT_STEP_PRICE));
    state->visited_prev = visited_now;
    if (visited_now - state->visited_start > SHTEXT_WORK) {
        run->not_ours = true;
        return false;
    }
    return found;
}

static bool swap_empty_step(shtext_run *run, swap_state *state) {
    core_str_t old = run->editing.space;
    if (state->place == old.len) return false;
    if (shtext_byte(old, state->place) >= SHTEXT_ASCII) {
        run->not_ours = true;
        return false;
    }
    if (!write_bytes(state->out, &state->length, shtext_part(old, state->place, state->place + 1u))) {
        run->not_ours = true;
        return false;
    }
    state->place++;
    return true;
}

static bool swap_replace(shtext_run *run, const shtext_command *command, swap_state *state, size_t end) {
    core_str_t old = run->editing.space;
    size_t begin = run->call.matcher->found[0];
    state->count++;
    if (!write_bytes(state->out, &state->length, shtext_part(old, state->place, begin))) return false;
    bool ok = state->count < command->number
        ? write_bytes(state->out, &state->length, shtext_part(old, begin, end))
        : write_new(run, command->text, state);
    if (!ok) return false;
    state->replaced = state->replaced || state->count >= command->number;
    state->place = end;
    state->last = end;
    return true;
}

static bool swap_hit(shtext_run *run, const shtext_command *command, swap_state *state) {
    size_t begin = run->call.matcher->found[0];
    size_t end = run->call.matcher->found[1];
    if (begin == end && begin == state->last) return swap_empty_step(run, state);
    if (!swap_replace(run, command, state, end)) {
        run->not_ours = true;
        return false;
    }
    return !state->replaced || command->all;
}

static bool finish_swap(shtext_run *run, swap_state *state) {
    core_str_t old = run->editing.space;
    if (run->not_ours || !state->replaced) return false;
    if (!write_bytes(state->out, &state->length, shtext_part(old, state->place, old.len))) {
        run->not_ours = true;
        return false;
    }
    run->editing.space = (core_str_t){state->out, state->length};
    run->editing.side = 1u - run->editing.side;
    return true;
}

bool shtext_swap(shtext_run *run, shtext_command *command) {
    const shtext_pattern *pattern = &run->call.memory->patterns[command->pattern];
    swap_state state = {
        .out = run->call.memory->spaces[run->editing.side],
        .last = SIZE_MAX,
        .visited_start = run->call.matcher->visited,
        .visited_prev = run->call.matcher->visited,
    };
    if (!shtext_fits(run, command->pattern)) {
        run->not_ours = true;
        return false;
    }
    while (state.place <= run->editing.space.len && swap_find(run, pattern, &state)) {
        if (!swap_hit(run, command, &state)) break;
    }
    return finish_swap(run, &state);
}
