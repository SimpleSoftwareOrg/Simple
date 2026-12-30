#include <string.h>

#include "lib/ds/shrun/src/shrun_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

typedef struct shrun_part {
    size_t from;
    size_t len;
} shrun_part;

typedef struct shrun_glob_state {
    core_str_t pattern;
    size_t count;
    shrun_part parts[SHRUN_PARTS];
    size_t depth;
    uint32_t limit;
} shrun_glob_state;

static bool strip_lead(shrun *run, core_str_t pattern, size_t *spot) {
    *spot = 0;
    run->found[0].shown = 0;
    if (pattern.len == 0 || pattern.ptr[0] != '/') return true;
    if (!core_str_starts_with(pattern, run->call.place) || pattern.len <= run->call.place.len) return shrun_other(run);
    if (pattern.ptr[run->call.place.len] != '/') return shrun_other(run);
    if (run->call.place.len >= sizeof run->found_shown) return shrun_other(run);
    *spot = run->call.place.len + 1u;
    memcpy(run->found_shown, pattern.ptr, *spot);
    run->found[0].shown = *spot;
    return true;
}

static bool push_part(shrun *run, shrun_glob_state *state, shrun_part part, size_t *active) {
    core_str_t piece = {state->pattern.ptr + part.from, part.len};
    if (state->count >= SHRUN_PARTS) return shrun_other(run);
    if (core_str_eq(piece, core_str_from_cstr(".."))) return shrun_other(run);
    if (shrun_is_active(piece)) (*active)++;
    state->parts[state->count] = part;
    state->count++;
    return true;
}

static bool split_parts(shrun *run, core_str_t pattern, shrun_glob_state *state) {
    size_t spot = 0;
    size_t active = 0;
    size_t start = 0;
    state->pattern = pattern;
    state->count = 0;
    if (!strip_lead(run, pattern, &spot)) return false;
    start = spot;
    while (spot <= pattern.len) {
        if (spot == pattern.len || pattern.ptr[spot] == '/') {
            if (!push_part(run, state, (shrun_part){start, spot - start}, &active)) return false;
            start = spot + 1u;
        }
        spot++;
    }
    return active <= SHRUN_ACTIVE_LIMIT ? true : shrun_other(run);
}

static bool has_wide_name(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        if ((uint8_t)name.ptr[index] >= UTF8_ONE_BYTE_LIMIT) return true;
    }
    return false;
}

static bool has_qmark_or_class(core_str_t part) {
    size_t spot = 0;
    while (spot < part.len) {
        char sign = part.ptr[spot];
        if (sign == '?' || sign == '[') return true;
        spot += sign == '\\' ? SHRUN_ESCAPED_SIGN : 1u;
    }
    return false;
}

static bool push_shown(shrun *run, size_t at_len, core_str_t name, bool slash) {
    size_t need = name.len + (slash ? 1u : 0u);
    if (need > sizeof run->found_shown - at_len) return shrun_other(run);
    if (name.len != 0) memcpy(run->found_shown + at_len, name.ptr, name.len);
    if (slash) run->found_shown[at_len + name.len] = '/';
    return true;
}

static bool push_path(shrun *run, size_t at_len, core_str_t name, size_t *out_len) {
    size_t need = name.len + (at_len != 0 ? 1u : 0u);
    if (need >= sizeof run->found_path - at_len) return shrun_other(run);
    if (at_len != 0) run->found_path[at_len] = '/';
    if (name.len != 0) memcpy(run->found_path + at_len + (at_len != 0 ? 1u : 0u), name.ptr, name.len);
    *out_len = at_len + need;
    return true;
}

static bool emit_hit(shrun *run, shrun_glob_state *state, size_t shown_len, size_t path_len) {
    if (state->depth + 1u == state->count) {
        if (run->word_count >= state->limit) return shrun_other(run);
        return shrun_add_word(run, (core_str_t){run->found_shown, shown_len});
    }
    state->depth++;
    run->found[state->depth] = (shrun_found){.shown = shown_len, .path = path_len};
    return true;
}

static bool step_same(shrun *run, shrun_glob_state *state, core_str_t part) {
    shrun_found *slot = &run->found[state->depth];
    treerows_entry entry = {0};
    bool last = state->depth + 1u == state->count;
    if (slot->taken) {
        return false;
    }
    slot->taken = true;
    if (!shrun_tree_look(run, (core_str_t){run->found_path, slot->path}, &entry)) return false;
    if (entry.row != NULL) return false;
    if (!push_shown(run, slot->shown, part, !last)) return false;
    return emit_hit(run, state, slot->shown + part.len + (last ? 0u : 1u), slot->path);
}

static bool unescape_part(shrun *run, core_str_t part, size_t base_off, size_t *name_len) {
    *name_len = 0;
    for (size_t spot = 0; spot < part.len; spot++) {
        if (part.ptr[spot] == '\\') spot++;
        if (spot >= part.len) break;
        if (base_off + *name_len >= sizeof run->found_path - 1u) return shrun_other(run);
        run->found_path[base_off + *name_len] = part.ptr[spot];
        (*name_len)++;
    }
    return true;
}

static bool literal_emit(shrun *run, shrun_glob_state *state, size_t base_off, size_t name_len) {
    shrun_found *slot = &run->found[state->depth];
    bool last = state->depth + 1u == state->count;
    if (!push_shown(run, slot->shown, (core_str_t){run->found_path + base_off, name_len}, !last)) return false;
    return emit_hit(run, state, slot->shown + name_len + (last ? 0u : 1u), base_off + name_len);
}

static bool step_literal(shrun *run, shrun_glob_state *state, core_str_t part) {
    shrun_found *slot = &run->found[state->depth];
    size_t base_off = slot->path + (slot->path != 0 ? 1u : 0u);
    size_t name_len = 0;
    bool last = state->depth + 1u == state->count;
    treerows_entry entry = {0};
    core_str_t path = {0};
    if (slot->taken) return false;
    slot->taken = true;
    if (slot->path != 0) run->found_path[slot->path] = '/';
    if (!unescape_part(run, part, base_off, &name_len)) return false;
    path = (core_str_t){run->found_path, base_off + name_len};
    if (!shrun_tree_look(run, path, &entry)) return shrun_tree_emptied(run, path) ? shrun_other(run) : false;
    if (!last && entry.row != NULL) return shrun_tree_is_link(entry.row) ? shrun_other(run) : false;
    return literal_emit(run, state, base_off, name_len);
}

static bool skip_active(shrun *run, core_str_t part, core_str_t name) {
    if (name.len != 0 && name.ptr[0] == '.' && part.ptr[0] != '.') return true;
    if (has_wide_name(name) && has_qmark_or_class(part)) return !shrun_other(run);
    return !shrun_match(part, name);
}

static bool step_active_one(shrun *run, shrun_glob_state *state, core_str_t part, treerows_entry entry) {
    shrun_found *slot = &run->found[state->depth];
    bool last = state->depth + 1u == state->count;
    size_t next_path = 0;
    if (skip_active(run, part, entry.name)) return run->answer == SHRUN_MORE;
    if (!last && entry.row != NULL) return shrun_tree_is_link(entry.row) ? shrun_other(run) : true;
    if (!push_path(run, slot->path, entry.name, &next_path)) return false;
    if (!push_shown(run, slot->shown, entry.name, !last)) return false;
    return emit_hit(run, state, slot->shown + entry.name.len + (last ? 0u : 1u), next_path);
}

static bool step_active(shrun *run, shrun_glob_state *state, core_str_t part) {
    shrun_found *slot = &run->found[state->depth];
    treerows_entry entry = {0};
    if (!slot->taken) {
        if (!shrun_tree_look(run, (core_str_t){run->found_path, slot->path}, &entry) || entry.row != NULL) return false;
        slot->taken = true;
    }
    while (shrun_tree_list(run, (core_str_t){run->found_path, slot->path}, &slot->cursor, &entry)) {
        size_t before = state->depth;
        if (run->answer != SHRUN_MORE) return false;
        if (!step_active_one(run, state, part, entry)) return false;
        if (state->depth != before) return true;
    }
    return run->answer == SHRUN_MORE;
}

static void sift_word(core_str_t *words, size_t index, size_t gap) {
    core_str_t hold = words[index];
    size_t spot = index;
    while (spot >= gap && shrun_tree_order(words[spot - gap], hold) > 0) {
        words[spot] = words[spot - gap];
        spot -= gap;
    }
    words[spot] = hold;
}

enum { KNUTH_GAP_FACTOR = 3 };

static void sort_words(core_str_t *words, size_t count) {
    size_t gap = 1;
    while (gap < count / KNUTH_GAP_FACTOR) gap = gap * KNUTH_GAP_FACTOR + 1u;
    while (gap >= 1u) {
        for (size_t index = gap; index < count; index++) sift_word(words, index, gap);
        gap /= KNUTH_GAP_FACTOR;
    }
}

static bool glob_step(shrun *run, shrun_glob_state *state, bool *kept) {
    core_str_t part = {state->pattern.ptr + state->parts[state->depth].from, state->parts[state->depth].len};
    size_t before = state->depth;
    if (part.len == 0 || (part.len == 1u && part.ptr[0] == '.')) {
        *kept = step_same(run, state, part);
    } else if (shrun_is_active(part)) {
        if (!step_active(run, state, part)) return false;
        *kept = state->depth != before;
    } else {
        *kept = step_literal(run, state, part);
    }
    return run->answer == SHRUN_MORE;
}

bool shrun_glob(shrun *run, core_str_t pattern, uint32_t limit) {
    shrun_glob_state state = {.limit = limit};
    uint32_t start = run->word_count;
    if (!split_parts(run, pattern, &state)) return false;
    run->found[0].path = 0;
    run->found[0].taken = false;
    run->found[0].cursor = (treerows_cursor){0};
    for (;;) {
        size_t before = state.depth;
        bool kept = false;
        if (!glob_step(run, &state, &kept)) return false;
        if (!kept && state.depth == before) {
            if (state.depth == 0) break;
            state.depth--;
        }
    }
    sort_words(run->words + start, run->word_count - start);
    return true;
}
