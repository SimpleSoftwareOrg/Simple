#include "tools/design/check/src/designcheck_internal.h"

static uint32_t find_rule_index(const designcheck_state *state, uint32_t file_index, core_str_t code) {
    for (uint32_t index = 0; index < state->rule_count; index++) {
        if (state->rules[index].file_index == file_index && core_str_eq(state->rules[index].code, code)) return index;
    }
    return DESIGNFIT_NONE;
}

static bool add_ex_fields(designcheck_state *state, core_str_t text, uint32_t *out_start, uint32_t *out_count) {
    *out_start = state->ex_field_count;
    *out_count = 0u;
    core_str_t rest = text;
    core_str_t fname;
    core_str_t fvalue;
    while (rest.len > 0u && designform_field(&rest, &fname, &fvalue)) {
        uint32_t field_id = 0;
        if (!designcheck_intern_field(state, fname, &field_id)) return false;
        if (!designcheck_has_room(state, DESIGNCHECK_TABLE_EX_FIELDS, state->ex_field_count)) return false;
        state->ex_fields[state->ex_field_count++] = field_id;
        (*out_count)++;
    }
    return true;
}

static designpath_role role_for_word(uint8_t word) {
    if (word == DESIGNFORM_GIVEN) return DESIGNPATH_GIVEN;
    if (word == DESIGNFORM_WHEN) return DESIGNPATH_WHEN;
    if (word == DESIGNFORM_THEN) return DESIGNPATH_THEN;
    return DESIGNPATH_NEVER;
}

static bool add_one_ex_event(designcheck_state *state, const designform_line *event_line) {
    uint32_t event_id = 0;
    uint32_t fstart = 0;
    uint32_t fcount = 0;
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_EX_EVENTS, state->ex_event_count)) return false;
    if (!designcheck_intern_event(state, event_line->name, &event_id)) return false;
    if (!add_ex_fields(state, event_line->text, &fstart, &fcount)) return false;
    state->ex_events[state->ex_event_count++] = (designpath_event){role_for_word(event_line->word), event_id, &state->ex_fields[fstart], fcount};
    return true;
}

static bool refuse_example(designcheck_state *state) {
    designcheck_said said = designcheck_say_form(DESIGNFORM_NO_RULE);
    designcheck_set_error(state, (designcheck_place){state->scratch.at_file, state->scratch.at_line}, said.rule, core_str_from_cstr(said.text));
    return false;
}

static bool add_example(designcheck_state *state, uint32_t file_index, const designform_line *line) {
    uint32_t rule_index = find_rule_index(state, file_index, line->other);
    state->scratch.at_line = line->number;
    if (rule_index == DESIGNFIT_NONE) return refuse_example(state);
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_EXAMPLES, state->example_count)) return false;
    state->rules[rule_index].has_example = true;
    uint32_t first = state->ex_event_count;
    uint32_t count = 0u;
    const designform_line *event_line = designform_example_event(&state->scratch.form, line);
    while (event_line != NULL) {
        state->scratch.at_line = event_line->number;
        if (!add_one_ex_event(state, event_line)) return false;
        count++;
        event_line = designform_example_event(&state->scratch.form, event_line);
    }
    uint32_t slot = state->example_count++;
    state->examples[slot] = (designcheck_example_info){file_index, rule_index, line->number, line->name, first, count};
    state->path_examples[slot] = (designpath_example){state->rules[rule_index].rule_id, &state->ex_events[first], count};
    return true;
}

bool designcheck_extract_examples(designcheck_state *state, uint32_t file_index) {
    const designform_line *example_line = designform_next(&state->scratch.form, DESIGNFORM_EXAMPLE, NULL);
    while (example_line != NULL) {
        if (!add_example(state, file_index, example_line)) return false;
        example_line = designform_next(&state->scratch.form, DESIGNFORM_EXAMPLE, example_line);
    }
    return true;
}

bool designcheck_extract_lines(designcheck_state *state, uint32_t file_index, uint32_t part) {
    const designform *form = &state->scratch.form;
    designcheck_file_info *info = &state->files[file_index];
    state->scratch.at_file = info->filename;
    for (uint32_t index = 0; index < form->count; index++) {
        const designform_line *line = &form->lines[index];
        state->scratch.at_line = line->number;
        (void)designcheck_extract_meta(info, line);
        if (info->kind == DESIGNFORM_DESIGN && !designcheck_handle_design_line(state, part, line)) return false;
        if (line->word == DESIGNFORM_RULE && !designcheck_add_rule(state, file_index, line)) return false;
    }
    return designcheck_extract_examples(state, file_index);
}
