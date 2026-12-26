#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

static void record_one_no(designcheck_state *state, uint32_t file_index) {
    if (state->files[file_index].one_answer == DESIGNFORM_NO && !state->has_one_no) {
        state->has_one_no = true;
        state->one_no_file = file_index;
    }
}

static bool check_dup_name(designcheck_state *state, uint32_t file_index) {
    const designform_line *name_line = designform_next(&state->scratch.form, DESIGNFORM_NAME, NULL);
    if (name_line == NULL) return false;
    for (uint32_t before = 0; before < state->part_count; before++) {
        if (core_str_eq(state->files[state->part_files[before]].name, name_line->name)) {
            designcheck_place where = {state->files[file_index].filename, name_line->number};
            designcheck_add_finding_text(state, where, "duplicate_part", "another design already uses this part name");
            return true;
        }
    }
    return false;
}

static bool parse_file_form(designcheck_state *state, const designcheck_input_file *input) {
    designform_refusal why = {0};
    if (!designform_read(input->text, &state->scratch.form, &why)) {
        designcheck_said said = designcheck_say_form(why.reason);
        designcheck_set_error(state, (designcheck_place){input->name, why.line}, said.rule, core_str_from_cstr(said.text));
        return false;
    }
    designform_kind kind = state->scratch.form.kind;
    if (kind != DESIGNFORM_DESIGN && kind != DESIGNFORM_ANALYSIS) {
        designcheck_set_error(state, (designcheck_place){input->name, 2u}, "bad_kind", core_str_from_cstr("expected design or analysis"));
        return false;
    }
    return true;
}

static bool load_one_file(designcheck_state *state, uint32_t index, const designcheck_input_file *input) {
    if (!parse_file_form(state, input)) return false;
    designform_kind kind = state->scratch.form.kind;
    designcheck_file_info *info = &state->files[index];
    info->filename = input->name;
    info->kind = (uint8_t)kind;
    (void)designform_hash(input->text, info->hash);
    if (kind == DESIGNFORM_DESIGN && check_dup_name(state, index)) return true;
    uint32_t part = kind == DESIGNFORM_DESIGN ? state->part_count : DESIGNFIT_NONE;
    if (part != DESIGNFIT_NONE) state->part_files[part] = index;
    if (!designcheck_extract_lines(state, index, part)) return false;
    record_one_no(state, index);
    if (kind == DESIGNFORM_DESIGN) state->part_count++;
    return true;
}

static bool compute_tree_hash(designcheck_state *state) {
    core_buf_t buf;
    if (!core_buf_init(&buf, state->scratch.hash_text, sizeof state->scratch.hash_text)) return false;
    for (uint32_t index = 0; index < state->file_count; index++) {
        core_buf_put_str(&buf, state->files[index].filename);
        core_buf_put_char(&buf, ' ');
        designcheck_put_hex(&buf, state->files[index].hash);
        core_buf_put_char(&buf, '\n');
    }
    if (core_buf_overflow(&buf)) return false;
    return designform_hash(core_buf_str(&buf), state->tree_hash);
}

bool designcheck_load_all(const designcheck_input_file *files, uint32_t file_count, designcheck_state *state) {
    if (file_count == 0u) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr("."), 0u}, "empty_folder", core_str_from_cstr("no .design files found"));
        return false;
    }
    if (file_count > DESIGNCHECK_FILES) {
        designcheck_set_error(state, (designcheck_place){files[DESIGNCHECK_FILES].name, 0u}, "too_many_files",
                              core_str_from_cstr("more than 64 .design files"));
        return false;
    }
    state->file_count = file_count;
    for (uint32_t index = 0; index < file_count; index++) {
        if (!load_one_file(state, index, &files[index])) return false;
    }
    if (!compute_tree_hash(state)) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr("."), 0u}, "too_many", core_str_from_cstr("tree hash limit"));
        return false;
    }
    return true;
}
