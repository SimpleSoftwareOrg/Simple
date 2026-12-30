#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

typedef struct glob_state {
    size_t sign;
    size_t place;
    size_t star;
    size_t mark;
} glob_state;

static bool is_hidden_dot(core_str_t name, size_t place) {
    return name.ptr[place] == '.' && (place == 0u || name.ptr[place - 1u] == '/');
}

static bool take_glob_char(core_str_t pattern, core_str_t name, glob_state *state) {
    if (state->sign >= pattern.len) return false;
    if (pattern.ptr[state->sign] == '*' && !is_hidden_dot(name, state->place)) {
        state->star = state->sign;
        state->sign++;
        state->mark = state->place;
        return true;
    }
    if (pattern.ptr[state->sign] != '*' && pattern.ptr[state->sign] == name.ptr[state->place]) {
        state->sign++;
        state->place++;
        return true;
    }
    return false;
}

static bool glob_step(core_str_t pattern, core_str_t name, glob_state *state) {
    if (take_glob_char(pattern, name, state)) return true;
    if (state->star != CORE_NPOS && name.ptr[state->mark] != '/') {
        state->mark++;
        state->place = state->mark;
        state->sign = state->star + 1u;
        return true;
    }
    return false;
}

bool buildgraph_fits(core_str_t pattern, core_str_t name) {
    glob_state state = {0, 0, CORE_NPOS, 0};
    while (state.place < name.len) {
        if (!glob_step(pattern, name, &state)) return false;
    }
    while (state.sign < pattern.len && pattern.ptr[state.sign] == '*') state.sign++;
    return state.sign == pattern.len;
}

static bool is_bad_glob_sign(char sign) {
    static const char forbidden[] = "?[]{}\\";
    return memchr(forbidden, sign, sizeof forbidden - 1u) != NULL;
}

static bool bad_glob_text(core_str_t pattern) {
    for (size_t index = 0; index < pattern.len; index++) {
        if (is_bad_glob_sign(pattern.ptr[index])) return true;
        if (pattern.ptr[index] == '*' && index + 1u < pattern.len && pattern.ptr[index + 1u] == '*') return true;
    }
    return false;
}

bool buildgraph_pattern_bad(const buildgraph *graph, const buildgraph_target *target, const buildgraph_part *part) {
    if (bad_glob_text(buildgraph_text(graph, part->text))) return true;
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        const buildgraph_part *other = &graph->parts[target->first_part + offset];
        if (other->sort != BUCKREAD_LEFT_OUT || other->glob != part->glob) continue;
        if (bad_glob_text(buildgraph_text(graph, other->text))) return true;
    }
    return false;
}

uint32_t buildgraph_part_file(const buildgraph *graph, uint32_t target_index, uint32_t part_index) {
    const buildgraph_target *target = &graph->targets[target_index];
    core_str_t folder = buildgraph_text(graph, graph->packages[target->package].path);
    core_str_t name = buildgraph_text(graph, graph->parts[part_index].text);
    char full[BUILDGRAPH_PATH_MOST];
    if (folder.len == 0) return buildgraph_file_at(graph, name);
    if (folder.len >= BUILDGRAPH_PATH_MOST || name.len > BUILDGRAPH_PATH_MOST - 1u - folder.len) return BUILDGRAPH_NONE;
    memcpy(full, folder.ptr, folder.len);
    full[folder.len] = '/';
    memcpy(full + folder.len + 1u, name.ptr, name.len);
    return buildgraph_file_at(graph, (core_str_t){full, folder.len + 1u + name.len});
}
