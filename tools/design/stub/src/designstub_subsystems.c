#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static uint32_t file_named(const designstub_state *state, core_str_t name) {
    for (uint32_t part = 0; part < state->check.part_count; part++) {
        uint32_t file = state->check.part_files[part];
        if (core_str_eq(state->check.files[file].name, name)) return file;
    }
    return DESIGNSTUB_NONE;
}

static core_str_t subsystem_word(core_str_t part) {
    core_str_t tail = {NULL, 0u};
    if (!core_str_split_once(part, core_str_from_cstr("."), NULL, &tail)) return core_str_from_cstr("core");
    return designstub_first_word(tail);
}

static core_str_t subsystem_name(designstub_state *state, core_str_t part) {
    core_buf_t buf;
    (void)core_buf_init(&buf, state->scratch_path, sizeof state->scratch_path);
    core_buf_put_str(&buf, designstub_first_word(part));
    core_buf_put_char(&buf, '.');
    core_buf_put_str(&buf, subsystem_word(part));
    return core_buf_str(&buf);
}

static void begin_subsystem(designstub_state *state, uint32_t leaf_file, core_str_t name) {
    designstub_subsys *sub = &state->subsystems[state->subsys_count++];
    uint32_t own_file = file_named(state, name);
    sub->file = own_file == DESIGNSTUB_NONE ? leaf_file : own_file;
    (void)designstub_copy_cstr(sub->name, sizeof sub->name, name);
    (void)designstub_copy_cstr(sub->system_name, sizeof sub->system_name, designstub_first_word(name));
    (void)designstub_copy_cstr(sub->subsys_name, sizeof sub->subsys_name, subsystem_word(name));
    designstub_make_c_name(sub->c_name, sizeof sub->c_name, name);
    designstub_make_upper(sub->upper_name, sizeof sub->upper_name, name);
    designstub_join(sub->folder,
                    (designstub_target){.form = "systems/$0/$1/catalog", .folder = sub->system_name, .name = sub->subsys_name});
}

bool designstub_find_subsystem(designstub_state *state, uint32_t leaf_file, uint32_t *found) {
    const designcheck_file_info *info = &state->check.files[leaf_file];
    designstub_place where = {info->filename, info->name_line};
    core_str_t name = subsystem_name(state, info->name);
    if (name.len > DESIGNSTUB_MAX_IDENT) {
        return designstub_state_error(state, where, (designstub_msg){"bad_name", "subsystem name exceeds 47 bytes"});
    }
    for (*found = 0u; *found < state->subsys_count; (*found)++) {
        if (strcmp(state->subsystems[*found].name, state->scratch_path) == 0) return true;
    }
    if (state->subsys_count == DESIGNSTUB_MAX_SUBSYSTEMS) {
        return designstub_state_error(state, where, (designstub_msg){"too_many", "more than 5 subsystems"});
    }
    begin_subsystem(state, leaf_file, name);
    return true;
}
