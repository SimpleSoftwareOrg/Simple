#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "lib/base/core/parse.h"
#include "tools/landfit/src/landfit_internal.h"

enum { GUARD_ROWS = 4, LAST_CONTROL_BYTE = 127, GUARD_TAIL_BYTES = 64 };

typedef struct landfit_guard_row {
    int32_t code;
    uint32_t means;
    const char *said;
} landfit_guard_row;

typedef struct landfit_guard_names {
    char before[GITRUN_PATH_BYTES + 1];
    char after[GITRUN_PATH_BYTES + 1];
    char changed[GITRUN_PATH_BYTES + 1];
} landfit_guard_names;

static const landfit_guard_row guard_rows[GUARD_ROWS] = {
    {0, LANDORDER_PROTECTED_NOBODY, "answer\tnobody\t"},
    {10, LANDORDER_PROTECTED_TWO_READERS, "answer\ttwo readers\t"},
    {11, LANDORDER_PROTECTED_OWNER, "answer\tthe owner\t"},
    {12, LANDORDER_PROTECTED_JUDGE_ALONE, "answer\tthe judge alone\t"},
};

static landfit_guard_names guard_names;
static size_t guard_changed;

static core_str_t last_line(core_str_t output) {
    if (output.len == 0u || output.ptr[output.len - 1u] != '\n') return (core_str_t){NULL, 0u};
    size_t start = output.len - 1u;
    while (start > 0u && output.ptr[start - 1u] != '\n') start--;
    return (core_str_t){output.ptr + start, output.len - start - 1u};
}

static bool is_sum(core_str_t text, bool is_nobody, size_t changed) {
    char tail_text[GUARD_TAIL_BYTES];
    core_buf_t tail;
    uint64_t found = 0u;
    size_t digits = 0u;
    if (changed == 0u) return false;
    while (digits < text.len && text.ptr[digits] >= '0' && text.ptr[digits] <= '9') digits++;
    if (!core_parse_u64((core_str_t){text.ptr, digits}, &found) || found > changed || (found == 0u) != is_nobody) return false;
    (void)core_buf_init(&tail, tail_text, sizeof tail_text);
    core_buf_put_str(&tail, core_str_from_cstr(" protected of "));
    core_buf_put_u64(&tail, changed);
    core_buf_put_str(&tail, core_str_from_cstr(" changed"));
    return core_str_eq((core_str_t){text.ptr + digits, text.len - digits}, core_buf_str(&tail));
}

uint32_t landfit_parse_guard(core_str_t output, int32_t code, size_t changed) {
    core_str_t line = last_line(output);
    for (uint32_t index = 0u; index < GUARD_ROWS; index++) {
        const landfit_guard_row *row = &guard_rows[index];
        core_str_t said = core_str_from_cstr(row->said);
        if (row->code != code || !core_str_starts_with(line, said)) continue;
        bool is_whole = is_sum((core_str_t){line.ptr + said.len, line.len - said.len}, code == 0, changed);
        return is_whole ? row->means : LANDORDER_PROTECTED_NOT_KNOWN;
    }
    return LANDORDER_PROTECTED_NOT_KNOWN;
}

bool landfit_guard_paths(char *paths, size_t length) {
    if (length == 0u || paths[length - 1u] != '\0') return false;
    for (size_t index = 0u; index < length; index++) {
        if (paths[index] == '\0') paths[index] = '\n';
        else if ((paths[index] >= 0 && paths[index] < ' ') || paths[index] == LAST_CONTROL_BYTE) return false;
    }
    return true;
}

static bool write_changed(landfit_git_state *state, const gitrun_id *before, const gitrun_id *after) {
    core_str_t paths = {NULL, 0u};
    if (landfit_op_diff_paths(state, before, after, &paths) != LANDFIT_GIT_OK) return false;
    if (!landfit_guard_paths(state->diff_buf, paths.len)) return false;
    guard_changed = 0u;
    for (size_t index = 0u; index < paths.len; index++) guard_changed += state->diff_buf[index] == '\n';
    FILE *file = fopen(guard_names.changed, "wbx");
    if (file == NULL) return false;
    bool written = fwrite(state->diff_buf, 1u, paths.len, file) == paths.len;
    return fclose(file) == 0 && written;
}

static bool lay_both(landfit_git_state *state, const gitrun_id *before, const gitrun_id *after) {
    return gitrun_lay(&state->handle, before, guard_names.before) == GITRUN_OK
        && gitrun_lay(&state->handle, after, guard_names.after) == GITRUN_OK;
}

static uint32_t ask_guard(landfit_git_state *state) {
    landfit_git_reset(state);
    landfit_git_word(state, false, state->guard_program, "");
    landfit_git_word(state, false, guard_names.before, "");
    landfit_git_word(state, false, guard_names.after, "");
    landfit_git_word(state, false, "--changed", "");
    landfit_git_word(state, false, guard_names.changed, "");
    landfit_git_word(state, true, "PATH=/usr/bin:/bin", "");
    landfit_git_word(state, true, "LC_ALL=C", "");
    landfit_git_word(state, true, "HOME=/nonexistent", "");
    if (!landfit_git_exec(state, state->guard_buf, sizeof state->guard_buf)) return LANDORDER_PROTECTED_NOT_KNOWN;
    return landfit_parse_guard((core_str_t){state->guard_buf, state->output_used}, state->code, guard_changed);
}

static bool name_places(const landfit_git_state *state) {
    return landfit_temp_name(state, guard_names.before, "-a") && landfit_temp_name(state, guard_names.after, "-b")
        && landfit_temp_name(state, guard_names.changed, "-changed");
}

uint32_t landfit_op_run_guard(void *context, const gitrun_id *before, const gitrun_id *after) {
    landfit_git_state *state = context;
    uint32_t answer = LANDORDER_PROTECTED_NOT_KNOWN;
    if (state->guard_program == NULL || state->guard_program[0] != '/') return answer;
    state->temp_seq += 1u;
    if (!name_places(state) || mkdir(guard_names.before, 0700) != 0) return answer;
    bool ready = mkdir(guard_names.after, 0700) == 0 && write_changed(state, before, after) && lay_both(state, before, after);
    if (ready) answer = ask_guard(state);
    landfit_temp_clear();
    return answer;
}
