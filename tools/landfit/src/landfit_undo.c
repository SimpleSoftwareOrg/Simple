#include <string.h>

#include "lib/fmt/landmark/landmark.h"
#include "lib/fmt/landorder/landorder.h"
#include "tools/landfit/src/landfit_internal.h"

typedef struct landfit_undo_span {
    gitrun_id end_commit;
    gitrun_id before_commit;
    uint32_t places_left;
} landfit_undo_span;

typedef struct landfit_undo_info {
    bool diff_ok;
    uint32_t layout;
} landfit_undo_info;

static landmark_mark undo_read_mark;
static core_buf_t undo_buf;
static char undo_text[256];
static landfit_join_try undo_attempt;
static landfit_undo_span undo_span;
static landfit_commit_info undo_commit_info;

static bool take_parent(landfit_room *room, const landfit_commit_info *info, landfit_undo_span *span) {
    if (info->parent_count == 0u) {
        landfit_set_why_cstr(room, "cannot take back root commit");
        return false;
    }
    span->before_commit = info->parent;
    return true;
}

static bool match_landing_step(landfit_env *env, uint32_t landing, const gitrun_id *current, landfit_undo_span *span) {
    bool matched = landmark_read(undo_commit_info.message, &undo_read_mark).fault == LANDMARK_FINE &&
                   undo_read_mark.landing == landing;
    if (span->places_left == 0u) {
        if (!matched) return false;
        span->end_commit = *current;
        span->places_left = undo_read_mark.total;
    }
    if (!matched || undo_read_mark.place != span->places_left) {
        landfit_set_why_cstr(env->room, "landing is not whole");
        return false;
    }
    span->places_left -= 1u;
    return span->places_left == 0u && take_parent(env->room, &undo_commit_info, span);
}

static bool read_history_commit(landfit_env *env, const gitrun_id *current) {
    landfit_git_status status = env->ops->read_commit(env->context, current, &undo_commit_info);
    if (status == LANDFIT_GIT_OK) return true;
    if (status == LANDFIT_GIT_MISSING) {
        env->room->fitted.content.fitted.result = LANDORDER_FITTED_NOT_HERE;
        landfit_set_why_cstr(env->room, "history commit missing");
    } else {
        landfit_set_why_cstr(env->room, "cannot read history commit");
    }
    return false;
}

static bool find_landing(landfit_env *env, uint32_t landing, landfit_undo_span *span) {
    gitrun_id current = env->room->stack_commits[0];
    for (uint32_t depth = 0u; depth < LANDFIT_HISTORY; depth++) {
        if (!read_history_commit(env, &current)) return false;
        if (match_landing_step(env, landing, &current, span)) return true;
        if (env->room->fitted.content.fitted.why.len > 0u) return false;
        if (undo_commit_info.parent_count == 0u) { landfit_set_why_cstr(env->room, "landing not found"); return false; }
        current = undo_commit_info.parent;
    }
    landfit_set_why_cstr(env->room, "landing not found");
    return false;
}

static uint32_t classify_commit_diff(landfit_env *env, const landfit_commit_info *info, const gitrun_id *current) {
    landfit_room *room = env->room;
    core_str_t diff = {NULL, 0u};
    if (env->ops->diff_paths(env->context, &info->parent, current, &diff) != LANDFIT_GIT_OK) {
        return LANDORDER_BUILT_ON_NOT_KNOWN;
    }
    memset(&room->step_dirs, 0, sizeof room->step_dirs);
    landfit_folders_of(&room->step_dirs, diff, &room->buck_dirs);
    if (room->step_dirs.incomplete) return LANDORDER_BUILT_ON_NOT_KNOWN;
    return landfit_graph_classify(&room->graph, &room->undone_dirs, &room->step_dirs, room->marked);
}

static bool inspect_later_commit(landfit_env *env, const gitrun_id *current, landorder_step *step) {
    if (env->ops->read_commit(env->context, current, &undo_commit_info) != LANDFIT_GIT_OK ||
        undo_commit_info.parent_count != 1u) {
        step->built_on = LANDORDER_BUILT_ON_NOT_KNOWN;
        return false;
    }
    uint32_t kind = classify_commit_diff(env, &undo_commit_info, current);
    if (kind == LANDORDER_BUILT_ON_NOTHING) return true;
    step->built_on = kind;
    if (kind != LANDORDER_BUILT_ON_NOT_KNOWN &&
        landmark_read(undo_commit_info.message, &undo_read_mark).fault == LANDMARK_FINE) {
        step->built_on_landing = undo_read_mark.landing;
    }
    return false;
}

static void check_later_work(landfit_env *env, const gitrun_id *end_commit, landorder_step *step) {
    gitrun_id current = env->room->stack_commits[0];
    const landfit_room *room = env->room;
    bool complete = room->graph.complete && !room->undone_dirs.incomplete && !room->buck_dirs.incomplete;
    step->built_on = complete ? LANDORDER_BUILT_ON_NOTHING : LANDORDER_BUILT_ON_NOT_KNOWN;
    step->built_on_landing = 0u;
    if (!complete) return;
    for (uint32_t depth = 0u; depth < LANDFIT_HISTORY && strcmp(current.hex, end_commit->hex) != 0; depth++) {
        if (!inspect_later_commit(env, &current, step)) return;
        current = undo_commit_info.parent;
    }
}

static bool commit_take_back(landfit_env *env, uint32_t landing, const gitrun_id *tree) {
    landfit_room *room = env->room;
    if (!core_buf_init(&undo_buf, undo_text, sizeof undo_text)) return false;
    core_buf_put_str(&undo_buf, core_str_from_cstr("Take back landing "));
    core_buf_put_u64(&undo_buf, landing);
    core_buf_put_char(&undo_buf, '\n');
    gitrun_commit_order order = {
        .tree = tree, .parent = &room->stack_commits[0], .person = core_str_from_cstr("landfit"),
        .address = core_str_from_cstr("landfit@example.invalid"), .seconds = room->order.content.fit.time,
        .message = core_buf_str(&undo_buf),
    };
    gitrun_id made_id;
    if (env->ops->make_commit(env->context, &order, &made_id) != LANDFIT_GIT_OK) {
        landfit_set_why_cstr(room, "cannot make undo commit");
        return false;
    }
    landfit_fill_hex(room->made_hex[0], sizeof room->made_hex[0], &made_id);
    room->fitted.content.fitted.step[0].made = core_str_from_cstr(room->made_hex[0]);
    return true;
}

static void load_undone_diff(landfit_env *env, const landfit_undo_span *span, landfit_undo_info *info) {
    landfit_room *room = env->room;
    core_str_t undone_diff = {NULL, 0u};
    info->diff_ok = env->ops->diff_paths(env->context, &span->before_commit, &span->end_commit, &undone_diff) ==
                    LANDFIT_GIT_OK;
    info->layout = info->diff_ok
                       ? (landfit_diff_has_layout(undone_diff) ? LANDORDER_LAYOUT_YES : LANDORDER_LAYOUT_NO)
                       : LANDORDER_LAYOUT_NOT_KNOWN;
    room->undone_dirs.incomplete = !info->diff_ok;
    landfit_folders_of(&room->undone_dirs, undone_diff, &room->buck_dirs);
}

static void collect_undone_folders(landfit_env *env, const landfit_undo_span *span, landfit_undo_info *info) {
    landfit_room *room = env->room;
    memset(&room->undone_dirs, 0, sizeof room->undone_dirs);
    load_undone_diff(env, span, info);
    (void)landfit_load_graph(env, (core_str_t){room->list_copy, room->list_len});
    (void)landfit_graph_mark_users(&room->graph, &room->undone_dirs, room->marked);
    room->fitted.content.fitted.steps = 1u;
    room->folder_used[0] = 0u;
}

static bool finish_undo_fit(landfit_env *env, uint32_t landing, const gitrun_id *tree) {
    landfit_room *room = env->room;
    landorder_step *step = &room->fitted.content.fitted.step[0];
    landfit_fill_hex(room->tree_hex[0], sizeof room->tree_hex[0], tree);
    step->tree = core_str_from_cstr(room->tree_hex[0]);
    step->made = core_str_from_cstr(landfit_zero_id);
    core_str_t step_diff = {NULL, 0u};
    bool diff_ok = env->ops->diff_paths(env->context, &room->stack_trees[0], tree, &step_diff) == LANDFIT_GIT_OK;
    step->layout = diff_ok ? (landfit_diff_has_layout(step_diff) ? LANDORDER_LAYOUT_YES : LANDORDER_LAYOUT_NO)
                           : LANDORDER_LAYOUT_NOT_KNOWN;
    step->protected = env->ops->run_guard(env->context, &room->stack_trees[0], tree);
    bool make_commit = env->options->make_commits || room->order.content.fit.make == LANDORDER_MAKE_TAKING_BACK;
    if (make_commit && !commit_take_back(env, landing, tree)) return false;
    room->fitted.content.fitted.result = LANDORDER_FITTED_FITS;
    return true;
}

static bool handle_undo_conflict(landfit_env *env, landfit_join_try *attempt, const landfit_undo_info *info) {
    landfit_room *room = env->room;
    landfit_conflict_counts counts = {0u, 0u};
    landfit_record_conflicts(room, attempt->joined.paths, &counts.found, &counts.kept);
    landfit_git_status resolved = landfit_resolve_made(env, 0u, attempt, &counts);
    if (resolved == LANDFIT_GIT_OK) {
        landfit_clear_conflicts(room);
        return true;
    }
    landfit_zero_step_ids(room, 0u);
    if (resolved == LANDFIT_GIT_ERROR) {
        room->fitted.content.fitted.result = LANDORDER_FITTED_REFUSED;
        return false;
    }
    room->fitted.content.fitted.step[0].layout = info->layout;
    if (resolved == LANDFIT_GIT_CONFLICT) room->fitted.content.fitted.result = LANDORDER_FITTED_CONFLICT_WITH_LATEST;
    return false;
}

static bool join_take_back(landfit_env *env, uint32_t landing, const landfit_undo_info *info) {
    undo_attempt = (landfit_join_try){
        .ours = env->room->stack_commits[0], .theirs = undo_span.before_commit, .base = undo_span.end_commit,
    };
    gitrun_join_order join_order = {&undo_attempt.ours, &undo_attempt.theirs, &undo_attempt.base};
    landfit_git_status status = env->ops->join(env->context, &join_order, &undo_attempt.joined);
    if (status == LANDFIT_GIT_CONFLICT && !handle_undo_conflict(env, &undo_attempt, info)) return false;
    if (status != LANDFIT_GIT_OK && status != LANDFIT_GIT_CONFLICT) {
        landfit_zero_step_ids(env->room, 0u);
        landfit_set_why_cstr(env->room, "undo join failed");
        return false;
    }
    return finish_undo_fit(env, landing, &undo_attempt.joined.tree);
}

bool landfit_run_take_back(landfit_env *env) {
    uint32_t landing = env->options->take_back != 0u ? env->options->take_back : env->room->order.content.fit.undoes;
    if (landing == 0u) {
        landfit_set_why_cstr(env->room, "missing landing number");
        return false;
    }
    memset(&undo_span, 0, sizeof undo_span);
    if (!find_landing(env, landing, &undo_span)) return false;
    landfit_undo_info undo_info = {false, LANDORDER_LAYOUT_NOT_KNOWN};
    collect_undone_folders(env, &undo_span, &undo_info);
    check_later_work(env, &undo_span.end_commit, &env->room->fitted.content.fitted.step[0]);
    landfit_collapse_folders(&env->room->undone_dirs, &env->room->fitted.content.fitted.step[0],
                             env->room->folder_out[0], &env->room->folder_used[0]);
    return join_take_back(env, landing, &undo_info);
}
