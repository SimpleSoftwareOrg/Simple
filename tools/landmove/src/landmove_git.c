#include <stdio.h>

#include "tools/landfit/src/landfit_internal.h"
#include "tools/landmove/landmove.h"

enum { GIT_FATAL = 128 };

static const char latest_name[] = "refs/heads/latest";

static landfit_git_status run_words(landfit_git_state *state, const char *const *words) {
    landfit_git_begin(state);
    for (size_t index = 0u; words[index] != NULL; index++) landfit_git_word(state, false, words[index], "");
    if (!landfit_git_exec(state, state->list_buf, sizeof state->list_buf)) return LANDFIT_GIT_ERROR;
    return state->code == 0 ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static core_str_t said_by(const landfit_git_state *state) {
    return (core_str_t){state->list_buf, state->output_used};
}

static landfit_git_status status_of(gitrun_result result) {
    return result == GITRUN_OK ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static landfit_git_status git_version(void *context, uint32_t *version) {
    landfit_git_state *state = context;
    const char *const words[] = {"version", NULL};
    if (run_words(state, words) != LANDFIT_GIT_OK) return LANDFIT_GIT_ERROR;
    return landmove_parse_version(said_by(state), version) ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static landfit_git_status git_place_of(void *context, gitrun_id *place) {
    landfit_git_state *state = context;
    gitrun_id read;
    landfit_git_status status = status_of(gitrun_id_of(&state->handle, core_str_from_cstr(latest_name), &read));
    if (status == LANDFIT_GIT_OK) *place = read;
    return status;
}

static landfit_git_status git_is_before(void *context, const gitrun_id *older, const gitrun_id *newer, bool *before) {
    landfit_git_state *state = context;
    return status_of(gitrun_is_before(&state->handle, older, newer, before));
}

static landfit_git_status git_newest(void *context, const gitrun_id *place, uint32_t *landing) {
    static landmark_mark mark;
    landfit_git_state *state = context;
    char most[24];
    (void)snprintf(most, sizeof most, "--max-count=%d", LANDMOVE_LANDINGS_READ);
    const char *const words[] = {"log", "-z", "--no-show-signature", "--encoding=none", "--basic-regexp", "--format=%B",
                                 "--grep=^Landing: [0-9]", most, place->hex, "--", NULL};
    if (run_words(state, words) != LANDFIT_GIT_OK) return LANDFIT_GIT_ERROR;
    return landmove_parse_newest(said_by(state), &mark, landing) ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static landfit_git_status git_diff_rows(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *rows) {
    landfit_git_state *state = context;
    const char *const words[] = {"diff-tree", "-r", "-z", "--raw", "--no-renames", "--no-abbrev", "--ignore-submodules=none",
                                 from->hex, into->hex, "--", NULL};
    landfit_git_status status = run_words(state, words);
    *rows = said_by(state);
    return status;
}

static landfit_git_status git_file_at(void *context, const gitrun_id *tree, const char *path, core_str_t *bytes) {
    landfit_git_state *state = context;
    char name[GITRUN_ID_BYTES + LANDMOVE_LIST_PATH_BYTES + 2];
    int length = snprintf(name, sizeof name, "%s:%s", tree->hex, path);
    if (length < 0 || (size_t)length >= sizeof name) return LANDFIT_GIT_ERROR;
    const char *const words[] = {"cat-file", "blob", name, NULL};
    landfit_git_status status = run_words(state, words);
    *bytes = said_by(state);
    return state->code == GIT_FATAL ? LANDFIT_GIT_MISSING : status;
}

static landfit_git_status git_move(void *context, const gitrun_id *from, const gitrun_id *into) {
    landfit_git_state *state = context;
    gitrun_move_order order = {.name = core_str_from_cstr(latest_name), .from = from, .into = into};
    gitrun_result result = gitrun_move(&state->handle, &order);
    bool locked = result == GITRUN_SAID_NO && core_str_find(gitrun_said(&state->handle), core_str_from_cstr(": cannot lock references")) != CORE_NPOS;
    return locked ? LANDFIT_GIT_CONFLICT : status_of(result);
}

const landmove_git_ops *landmove_git_table(void) {
    static landmove_git_ops ops = {
        .version = git_version, .place_of = git_place_of, .is_before = git_is_before, .newest = git_newest,
        .diff_rows = git_diff_rows, .file_at = git_file_at, .move = git_move,
    };
    ops.objects = landfit_git_table();
    return &ops;
}
