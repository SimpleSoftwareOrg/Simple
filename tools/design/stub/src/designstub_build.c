#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

void designstub_reset(designstub_state *state) {
    if (state != NULL) memset(state, 0, sizeof *state);
}

core_str_t designstub_file_text(const designstub_state *state, uint32_t index) {
    if (state == NULL || index >= state->file_count) return (core_str_t){NULL, 0u};
    const designstub_file *item = &state->files[index];
    return (core_str_t){state->pool + item->offset, item->length};
}

int32_t designstub_find_file(const designstub_state *state, const char *path) {
    if (state == NULL || path == NULL) return -1;
    for (uint32_t index = 0; index < state->file_count; index++) {
        if (strcmp(state->files[index].path, path) == 0) return (int32_t)index;
    }
    return -1;
}

static int copy_check_error(designstub_state *state, int code) {
    if (code == 2) {
        designstub_set_error(&state->error, (designstub_place){state->check.error.file, state->check.error.line},
                             (designstub_msg){state->check.error.rule, state->check.error.message});
        state->has_error = true;
    } else if (state->check.finding_count > 0u) {
        const designcheck_finding *first = &state->check.findings[0];
        designstub_set_error(&state->error, (designstub_place){first->file, first->line},
                             (designstub_msg){first->rule, first->message});
        state->has_error = true;
    }
    return code;
}

static int build_stubs(const designcheck_input_file *files, uint32_t file_count, designstub_state *state) {
    if (!designstub_scan_drafts(files, file_count, state) || !designstub_collect_modules(files, state)) return 1;
    if (!designstub_collect_libraries(state) || !designstub_name_all(state)) return 1;
    return designstub_emit_all(files, state) ? 0 : 2;
}

int designstub_build_inputs(const designcheck_input_file *files, uint32_t file_count,
                            const designcheck_options *options, designstub_state *state) {
    if (state == NULL) return 2;
    designstub_reset(state);
    int code = designcheck_run(files, file_count, options, &state->check);
    if (code != 0) return copy_check_error(state, code);
    return build_stubs(files, file_count, state);
}

int designstub_build_folder_again(const char *folder, const designcheck_options *options, designstub_state *state) {
    int code = designcheck_run_folder(folder, options, &state->check);
    if (code != 0) return copy_check_error(state, code);
    return build_stubs(state->check.scratch.inputs, state->check.file_count, state);
}

int designstub_build_folder(const char *folder, const designcheck_options *options, designstub_state *state) {
    if (state == NULL) return 2;
    designstub_reset(state);
    return designstub_build_folder_again(folder, options, state);
}
