#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static core_str_t last_folder_word(core_str_t folder) {
    core_str_t word = {NULL, 0u};
    core_str_t rest = folder;
    while (core_str_split_once(rest, core_str_from_cstr("/"), &word, &rest)) {}
    return word;
}

static bool take_folder(designstub_state *state, designstub_module *mod, const designcheck_input_file *files) {
    designform_refusal why = {0};
    if (!designform_read(files[mod->file].text, &state->form_buf, &why)) return false;
    core_str_t folder = designform_next(&state->form_buf, DESIGNFORM_MODULE, NULL)->name;
    if (designstub_folder_valid(folder)) {
        (void)designstub_copy_cstr(mod->folder, sizeof mod->folder, folder);
        return designstub_copy_cstr(mod->name, sizeof mod->name, last_folder_word(folder));
    }
    return designstub_state_error(state, designstub_file_place(state, mod->file, mod->line),
                                  (designstub_msg){"bad_path", "a module folder is words of small letters, digits and _, the last at most 47 bytes"});
}

static bool names_a_refusal(core_str_t event) {
    return core_str_find(event, core_str_from_cstr("refus")) != CORE_NPOS;
}

static bool part_refuses(const designstub_state *state, uint32_t part, uint32_t event_index) {
    if (names_a_refusal(core_str_from_cstr(state->events[event_index].name))) return true;
    for (uint32_t index = 0; index < state->check.give_count; index++) {
        const designcheck_give_ref *give = &state->check.give_refs[index];
        if (give->part != part || state->event_of[give->on_event] != event_index) continue;
        if (names_a_refusal(state->check.events[give->out_event])) return true;
    }
    return false;
}

static void take_lines(designstub_state *state, designstub_module *mod) {
    memset(state->taken, 0, sizeof state->taken);
    for (uint32_t index = 0; index < state->check.line_count; index++) {
        const designcheck_line_ref *row = &state->check.line_refs[index];
        uint32_t event_index = state->event_of[row->event];
        if (row->part != mod->part) continue;
        state->events[event_index].used = true;
        state->subsystems[mod->subsys].uses[event_index] = true;
        if (row->way == DESIGNFIT_IN) state->taken[event_index] = true;
    }
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (!state->taken[index]) continue;
        mod->refuses[mod->handler_count] = part_refuses(state, mod->part, index);
        mod->handlers[mod->handler_count++] = index;
    }
}

static bool add_module(designstub_state *state, uint32_t part, const designcheck_input_file *files) {
    designstub_module *mod = &state->modules[state->module_count];
    mod->part = part;
    mod->file = state->check.part_files[part];
    mod->line = state->check.files[mod->file].module_line;
    (void)designstub_copy_cstr(mod->part_name, sizeof mod->part_name, state->check.files[mod->file].name);
    if (!designstub_find_subsystem(state, mod->file, &mod->subsys) || !take_folder(state, mod, files)) return false;
    take_lines(state, mod);
    state->module_count++;
    return true;
}

bool designstub_collect_modules(const designcheck_input_file *files, designstub_state *state) {
    for (uint32_t file = 0; file < state->check.file_count; file++) state->part_of[file] = DESIGNSTUB_NONE;
    for (uint32_t part = 0; part < state->check.part_count; part++) state->part_of[state->check.part_files[part]] = part;
    for (uint32_t index = 0; index < state->check.file_count; index++) {
        uint32_t part = state->part_of[state->file_order[index]];
        if (part == DESIGNSTUB_NONE || !state->check.last_level[part]) continue;
        if (!add_module(state, part, files)) return false;
    }
    return true;
}
