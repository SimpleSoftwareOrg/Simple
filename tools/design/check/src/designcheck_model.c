#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

bool designcheck_intern_event(designcheck_state *state, core_str_t name, uint32_t *out_id) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (core_str_eq(state->events[index], name)) {
            *out_id = index;
            return true;
        }
    }
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_EVENTS, state->event_count)) return false;
    *out_id = state->event_count;
    state->events[state->event_count++] = name;
    return true;
}

bool designcheck_intern_field(designcheck_state *state, core_str_t name, uint32_t *out_id) {
    for (uint32_t index = 0; index < state->field_name_count; index++) {
        if (core_str_eq(state->field_names[index], name)) {
            *out_id = index;
            return true;
        }
    }
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_FIELD_NAMES, state->field_name_count)) return false;
    *out_id = state->field_name_count;
    state->field_names[state->field_name_count++] = name;
    return true;
}

bool designcheck_add_event_field(designcheck_state *state, uint32_t event_id, uint32_t field_id) {
    for (uint32_t index = 0; index < state->event_field_count; index++) {
        designpath_field entry = state->event_fields[index];
        if (entry.event == event_id && entry.field == field_id) return true;
    }
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_EVENT_FIELDS, state->event_field_count)) return false;
    state->event_fields[state->event_field_count++] = (designpath_field){event_id, field_id};
    return true;
}

uint32_t designcheck_find_part(const designcheck_state *state, core_str_t name) {
    for (uint32_t part = 0; part < state->part_count; part++) {
        if (core_str_eq(state->files[state->part_files[part]].name, name)) return part;
    }
    return DESIGNFIT_NONE;
}

static int compare_str(core_str_t left, core_str_t right) {
    size_t limit = left.len < right.len ? left.len : right.len;
    int cmp = limit > 0u ? memcmp(left.ptr, right.ptr, limit) : 0;
    if (cmp != 0) return cmp;
    if (left.len < right.len) return -1;
    return left.len > right.len ? 1 : 0;
}

static uint64_t fnv_mix(uint64_t hash, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        hash ^= (unsigned char)text.ptr[index];
        hash *= 1099511628211ull;
    }
    hash ^= 0xffu;
    return hash * 1099511628211ull;
}

static void sort_pairs(core_str_t *pairs, uint32_t count) {
    for (uint32_t outer = 0; outer < count; outer++) {
        for (uint32_t inner = outer + 1u; inner < count; inner++) {
            if (compare_str(pairs[inner], pairs[outer]) < 0) {
                core_str_t saved = pairs[outer];
                pairs[outer] = pairs[inner];
                pairs[inner] = saved;
            }
        }
    }
}

uint64_t designcheck_layout_hash(designcheck_state *state, core_str_t types) {
    core_str_t *pairs = state->scratch.draft_pairs;
    uint32_t count = 0u;
    core_str_t rest = types;
    core_str_t part;
    while (rest.len > 0u && count < DESIGNFORM_FIELDS) {
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &part, &rest);
        if (part.len > 0u) pairs[count++] = part;
    }
    if (count == 0u) return 0u;
    sort_pairs(pairs, count);
    uint64_t hash = 14695981039346656037ull;
    for (uint32_t index = 0; index < count; index++) hash = fnv_mix(hash, pairs[index]);
    return hash == 0u ? 1u : hash;
}

static void init_parts(designcheck_state *state) {
    for (uint32_t part = 0; part < state->part_count; part++) {
        const designcheck_file_info *info = &state->files[state->part_files[part]];
        state->parent_refs[part] = DESIGNFIT_NONE;
        state->parts[part] = (designfit_part){
            .name = part,
            .parent = DESIGNFIT_NONE,
            .last = info->has_module != 0u,
            .outside = info->outside != 0u,
        };
    }
}

static void assign_explicit_children(designcheck_state *state) {
    for (uint32_t index = 0; index < state->child_count; index++) {
        const designcheck_child_ref *ref = &state->child_refs[index];
        uint32_t child = designcheck_find_part(state, ref->child_name);
        const designcheck_file_info *pinfo = &state->files[state->part_files[ref->part]];
        if (child == DESIGNFIT_NONE) {
            designcheck_add_finding_text(state, (designcheck_place){pinfo->filename, ref->line}, "missing_child", "child design file is missing");
        } else if (state->parts[child].parent != DESIGNFIT_NONE) {
            designcheck_add_finding_text(state, (designcheck_place){pinfo->filename, ref->line}, "two_parents", "child already has a parent design");
        } else {
            state->parts[child].parent = ref->part;
            state->parent_refs[child] = index;
        }
    }
}

static uint32_t find_dotted_parent(const designcheck_state *state, uint32_t part) {
    core_str_t name = state->files[state->part_files[part]].name;
    for (size_t pos = name.len; pos > 0u; pos--) {
        if (name.ptr[pos - 1u] != '.') continue;
        uint32_t parent = designcheck_find_part(state, (core_str_t){name.ptr, pos - 1u});
        if (parent != DESIGNFIT_NONE) return parent;
    }
    return DESIGNFIT_NONE;
}

static void record_unlisted_child(designcheck_state *state, uint32_t part, uint32_t parent) {
    const designcheck_file_info *info = &state->files[state->part_files[part]];
    core_buf_t msg;
    if (!core_buf_init(&msg, state->scratch.work_text, sizeof state->scratch.work_text)) return;
    core_buf_put_str(&msg, core_str_from_cstr("the name puts this part below "));
    core_buf_put_str(&msg, state->files[state->part_files[parent]].name);
    core_buf_put_str(&msg, core_str_from_cstr(", but no design has a child line for it"));
    designcheck_add_finding(state, (designcheck_place){info->filename, info->name_line}, "unlisted_child", core_buf_str(&msg));
}

static void assign_dotted_parents(designcheck_state *state) {
    for (uint32_t part = 0; part < state->part_count; part++) {
        if (state->parts[part].parent != DESIGNFIT_NONE) continue;
        uint32_t parent = find_dotted_parent(state, part);
        if (parent == DESIGNFIT_NONE) continue;
        state->parts[part].parent = parent;
        record_unlisted_child(state, part, parent);
    }
}

static void mark_last_level(designcheck_state *state) {
    for (uint32_t part = 0; part < state->part_count; part++) state->last_level[part] = true;
    for (uint32_t part = 0; part < state->part_count; part++) {
        uint32_t parent = state->parts[part].parent;
        if (parent != DESIGNFIT_NONE) state->last_level[parent] = false;
    }
}

static const designcheck_draft_info *find_draft(const designcheck_state *state, uint32_t part, uint32_t event) {
    for (uint32_t index = 0; index < state->draft_count; index++) {
        if (state->drafts[index].part == part && state->drafts[index].event == event) return &state->drafts[index];
    }
    return NULL;
}

static bool has_fit_line(const designcheck_state *state, uint32_t count, const designfit_line *candidate) {
    for (uint32_t index = 0; index < count; index++) {
        const designfit_line *old = &state->lines[index];
        if (old->part == candidate->part && old->event == candidate->event && old->way == candidate->way &&
            old->partner == candidate->partner) {
            return true;
        }
    }
    return false;
}

static void resolve_lines_and_gives(designcheck_state *state) {
    uint32_t fit_count = 0u;
    for (uint32_t index = 0; index < state->line_count; index++) {
        designcheck_line_ref *ref = &state->line_refs[index];
        uint32_t partner = ref->partner_name.len == 0u ? DESIGNFIT_NONE : designcheck_find_part(state, ref->partner_name);
        ref->partner = partner;
        const designcheck_draft_info *draft = find_draft(state, ref->part, ref->event);
        ref->layout = draft != NULL ? draft->layout : 0u;
        designfit_line entry = {ref->layout, ref->part, ref->event, ref->partner, (designfit_way)ref->way};
        ref->merged = partner == DESIGNFIT_NONE && has_fit_line(state, fit_count, &entry);
        if (ref->merged) continue;
        state->lines[fit_count++] = entry;
    }
    state->fit_line_count = fit_count;
    for (uint32_t index = 0; index < state->give_count; index++) {
        const designcheck_give_ref *ref = &state->give_refs[index];
        state->gives[index] = (designfit_give){ref->part, ref->on_event, ref->out_event};
    }
}

void designcheck_resolve_tree(designcheck_state *state) {
    init_parts(state);
    assign_explicit_children(state);
    assign_dotted_parents(state);
    mark_last_level(state);
    resolve_lines_and_gives(state);
}
