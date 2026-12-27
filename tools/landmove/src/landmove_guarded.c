#include <string.h>

#include "tools/landmove/src/landmove_internal.h"

typedef struct landmove_side {
    const gitrun_id *file;
    char *store;
    bool there;
    bool plain;
} landmove_side;

static bool git_silent(landmove_env *env) {
    return landmove_end(env->room, LANDORDER_MOVED_NOT_DONE, "git: cannot list the changed files");
}

static guardfiles_file load(landmove_env *env, const landmove_side *side) {
    static const guardfiles_file nobody_can_compare = {"", GUARDFILES_FILE_BYTES + 1, true};
    core_str_t bytes;
    if (!side->there) return (guardfiles_file){"", 0u, false};
    if (!side->plain || env->ops->objects->read_blob(env->context, side->file, &bytes) != LANDFIT_GIT_OK) return nobody_can_compare;
    if (bytes.len > GUARDFILES_FILE_BYTES) return nobody_can_compare;
    if (bytes.len > 0u) memcpy(side->store, bytes.ptr, bytes.len);
    return (guardfiles_file){side->store, bytes.len & UINT32_MAX, true};
}

static bool load_list(landmove_env *env) {
    landmove_room *room = env->room;
    core_str_t bytes;
    room->list = (guardfiles_file){"", 0u, false};
    landfit_git_status status = env->ops->file_at(env->context, &room->old_tree, room->list_path, &bytes);
    if (status == LANDFIT_GIT_ERROR) return landmove_end(room, LANDORDER_MOVED_NOT_DONE, "git: cannot read the list of protected files");
    if (status != LANDFIT_GIT_OK || bytes.len > GUARDFILES_FILE_BYTES) return true;
    if (bytes.len > 0u) memcpy(room->list_store, bytes.ptr, bytes.len);
    room->list = (guardfiles_file){room->list_store, bytes.len & UINT32_MAX, true};
    return true;
}

static guardfiles_answer judge(landmove_room *room, const guardfiles_change *change) {
    guardfiles_answer answer;
    guardfiles_input input = {.list_path = core_str_from_cstr(room->list_path), .list = room->list, .changes = change, .change_count = 1u};
    return guardfiles_judge(&room->space, &input, &answer);
}

static guardfiles_ask ask_of_row(landmove_env *env, const landmove_row *row) {
    landmove_room *room = env->room;
    guardfiles_change change = {.path = row->path, .before = {"", 0u, row->before_there}, .after = {"", 0u, row->after_there}};
    if (!room->list.there) return GUARDFILES_ASK_OWNER;
    if (judge(room, &change) == GUARDFILES_NOT_PROTECTED) return GUARDFILES_ASK_NOBODY;
    change.before = load(env, &(landmove_side){&row->before, room->before_store, row->before_there, row->before_plain});
    change.after = load(env, &(landmove_side){&row->after, room->after_store, row->after_there, row->after_plain});
    return guardfiles_asks(judge(room, &change));
}

static bool ask_of_step(landmove_env *env, const landmove_step *step, guardfiles_ask *worst) {
    core_str_t rows;
    landmove_row row;
    *worst = GUARDFILES_ASK_NOBODY;
    if (env->ops->diff_rows(env->context, &step->parent, &step->commit, &rows) != LANDFIT_GIT_OK) return git_silent(env);
    while (rows.len > 0u) {
        if (!landmove_parse_row(&rows, &row)) return git_silent(env);
        guardfiles_ask asks = ask_of_row(env, &row);
        if (asks > *worst) *worst = asks;
    }
    return true;
}

static bool has_what_it_needs(landmove_room *room, const landmove_step *step, guardfiles_ask asks) {
    if (asks == GUARDFILES_ASK_JUDGECHANGE) {
        return landmove_no_change(room, LANDMOVE_WONT_JUDGE_ALONE, step->change, "a change of the judge is not moved here");
    }
    if (asks == GUARDFILES_ASK_OWNER && !step->owner) {
        return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, step->change, "a protected file needs the yes of an owner");
    }
    if (asks == GUARDFILES_ASK_TWO_READERS && step->readers < 2u) {
        return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, step->change, "a protected file needs two readers");
    }
    return true;
}

bool landmove_guarded(landmove_env *env) {
    guardfiles_ask asks;
    if (!load_list(env)) return false;
    for (uint32_t index = 0u; index < env->room->step_count; index++) {
        const landmove_step *step = &env->room->steps[index];
        if (!ask_of_step(env, step, &asks) || !has_what_it_needs(env->room, step, asks)) return false;
    }
    return true;
}
