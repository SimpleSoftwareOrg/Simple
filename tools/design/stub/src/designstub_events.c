#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static uint32_t find_event(const designstub_state *state, core_str_t name) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (core_str_eq(core_str_from_cstr(state->events[index].name), name)) return index;
    }
    return DESIGNSTUB_NONE;
}

static bool check_name(designstub_state *state, core_str_t name, size_t max_bytes, designstub_place where) {
    core_str_t bad = {NULL, 0u};
    if (designstub_name_valid(name, max_bytes, &bad)) return true;
    const char *reason = designstub_is_c_keyword(bad) ? "name is a word of C" : "name is invalid or too long";
    return designstub_state_error(state, where, (designstub_msg){"bad_name", reason});
}

static bool check_event_name(designstub_state *state, core_str_t name, designstub_place where) {
    if (!check_name(state, name, DESIGNSTUB_MAX_IDENT, where)) return false;
    if (core_str_find(name, core_str_from_cstr(".")) == CORE_NPOS) {
        return designstub_state_error(state, where, (designstub_msg){"bad_name", "event name needs at least two words"});
    }
    if (state->event_count < DESIGNSTUB_MAX_EVENTS) return true;
    return designstub_state_error(state, where, (designstub_msg){"too_many", "more than 256 events"});
}

static bool add_event(designstub_state *state, uint32_t file, const designform_line *line) {
    designstub_place where = designstub_file_place(state, file, line->number);
    if (!check_event_name(state, line->name, where)) return false;
    designstub_event *event = &state->events[state->event_count];
    (void)designstub_copy_cstr(event->name, sizeof event->name, line->name);
    designstub_make_c_name(event->c_name, sizeof event->c_name, line->name);
    designstub_make_upper(event->upper_name, sizeof event->upper_name, line->name);
    event->file = file;
    event->line = line->number;
    event->library = DESIGNSTUB_NONE;
    if (!designstub_layout_event(state, state->event_count, where, line->text)) return false;
    state->event_count++;
    return true;
}

static bool take_draft(designstub_state *state, uint32_t file, const designform_line *line) {
    uint32_t known = find_event(state, line->name);
    if (known == DESIGNSTUB_NONE) return add_event(state, file, line);
    if (designstub_same_layout(state, known, line->text)) return true;
    return designstub_state_error(state, designstub_file_place(state, file, line->number),
                                  (designstub_msg){"other_layout", "event draft differs from earlier definition"});
}

static bool scan_file(designstub_state *state, uint32_t file, core_str_t text) {
    const designcheck_file_info *info = &state->check.files[file];
    designform_refusal why = {0};
    if (info->kind != DESIGNFORM_DESIGN) return true;
    if (!check_name(state, info->name, DESIGNSTUB_MAX_PART_NAME, designstub_file_place(state, file, info->name_line))) return false;
    if (!designform_read(text, &state->form_buf, &why)) return false;
    const designform_line *line = designform_next(&state->form_buf, DESIGNFORM_EVENT, NULL);
    while (line != NULL) {
        if (!take_draft(state, file, line)) return false;
        line = designform_next(&state->form_buf, DESIGNFORM_EVENT, line);
    }
    return true;
}

static void order_files(designstub_state *state, uint32_t file_count) {
    for (uint32_t file = 0; file < file_count; file++) {
        uint32_t slot = file;
        while (slot > 0u && designstub_compare(state->check.files[file].name,
                                               state->check.files[state->file_order[slot - 1u]].name) < 0) {
            state->file_order[slot] = state->file_order[slot - 1u];
            slot--;
        }
        state->file_order[slot] = file;
    }
}

static void sort_events(designstub_state *state) {
    for (uint32_t outer = 0; outer < state->event_count; outer++) {
        for (uint32_t inner = outer + 1u; inner < state->event_count; inner++) {
            if (strcmp(state->events[inner].name, state->events[outer].name) >= 0) continue;
            state->scratch_event = state->events[outer];
            state->events[outer] = state->events[inner];
            state->events[inner] = state->scratch_event;
        }
    }
}

static bool every_event_has_a_draft(designstub_state *state) {
    for (uint32_t index = 0; index < state->check.line_count; index++) {
        const designcheck_line_ref *row = &state->check.line_refs[index];
        if (state->event_of[row->event] != DESIGNSTUB_NONE) continue;
        designstub_place where = designstub_file_place(state, state->check.part_files[row->part], row->file_line);
        return designstub_state_error(state, where, (designstub_msg){"missing_draft", "event has no draft definition"});
    }
    return true;
}

bool designstub_scan_drafts(const designcheck_input_file *files, uint32_t file_count, designstub_state *state) {
    order_files(state, file_count);
    for (uint32_t index = 0; index < file_count; index++) {
        uint32_t file = state->file_order[index];
        if (!scan_file(state, file, files[file].text)) return false;
    }
    sort_events(state);
    for (uint32_t index = 0; index < state->check.event_count; index++) {
        state->event_of[index] = find_event(state, state->check.events[index]);
    }
    return every_event_has_a_draft(state);
}
