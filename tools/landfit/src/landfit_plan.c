#include <string.h>

#include "lib/fmt/landorder/landorder.h"
#include "tools/landfit/src/landfit_internal.h"

static madefiles_answer plan_made_answer;
static char plan_probe_store[LANDFIT_PATH_STORE];
static core_str_t plan_probe_paths[LANDORDER_PATHS];
static landfit_join_try plan_attempt;
static landfit_join_try plan_probe;

_Static_assert(sizeof plan_made_answer.targets / sizeof plan_made_answer.targets[0] <= LANDORDER_TARGETS,
               "an answer holds every target of the table");

static bool should_make_commits(const landfit_env *env) {
    return env->options->make_commits || env->room->order.content.fit.make == LANDORDER_MAKE_COMMITS;
}

static bool verify_one_change(landfit_env *env, uint32_t index) {
    gitrun_id commit_id;
    gitrun_id tree_id;
    if (!gitrun_id_from(env->room->order.content.fit.change[index].commit, &commit_id)) {
        landfit_set_why_cstr(env->room, "invalid change commit");
        return false;
    }
    landfit_git_status status = env->ops->tree_of(env->context, &commit_id, &tree_id);
    if (status == LANDFIT_GIT_MISSING) {
        env->room->fitted.content.fitted.result = LANDORDER_FITTED_NOT_HERE;
        landfit_set_why_cstr(env->room, "change commit missing");
        return false;
    }
    if (status != LANDFIT_GIT_OK) {
        landfit_set_why_cstr(env->room, "cannot read change commit");
        return false;
    }
    return true;
}

static bool verify_changes_present(landfit_env *env) {
    for (uint32_t index = 0u; index < env->room->order.content.fit.changes; index++) {
        if (!verify_one_change(env, index)) return false;
    }
    return true;
}

static void record_made_targets(landfit_room *room, const madefiles_answer *answer) {
    landorder_fitted *fitted = &room->fitted.content.fitted;
    for (uint32_t index = 0u; index < answer->count; index++) {
        fitted->target[index].target = answer->targets[index];
    }
    fitted->targets = answer->count;
}

static void mark_make_again(landfit_room *room, uint32_t step_index) {
    room->fitted.content.fitted.result = LANDORDER_FITTED_MAKE_AGAIN;
    record_made_targets(room, &plan_made_answer);
    landfit_zero_step_ids(room, step_index);
}

static landfit_git_status run_replace_made(landfit_env *env, uint32_t step_index, landfit_join_try *attempt,
                                           uint32_t kept) {
    landfit_made_batch batch = {
        .paths = env->room->conflict_paths, .count = kept, .made_dir = env->options->made_dir,
    };
    gitrun_id resolved;
    landfit_git_status status = env->ops->replace_made(env->context, &attempt->joined.tree, &batch, &resolved);
    if (status == LANDFIT_GIT_OK) {
        attempt->joined.tree = resolved;
        return LANDFIT_GIT_OK;
    }
    if (status == LANDFIT_GIT_MISSING) {
        mark_make_again(env->room, step_index);
        return LANDFIT_GIT_MISSING;
    }
    core_str_t why = batch.failed_reason.len > 0u ? batch.failed_reason : core_str_from_cstr("made file refused");
    landfit_set_why(env->room, why);
    return LANDFIT_GIT_ERROR;
}

landfit_git_status landfit_resolve_made(landfit_env *env, uint32_t step_index, landfit_join_try *attempt,
                                        const landfit_conflict_counts *counts) {
    if (counts->found == 0u || counts->found > LANDORDER_PATHS || counts->kept != counts->found) return LANDFIT_GIT_CONFLICT;
    madefiles_sort(&env->room->made, env->room->conflict_paths, counts->kept, &plan_made_answer);
    if (plan_made_answer.kind != MADEFILES_ALL_MADE) return LANDFIT_GIT_CONFLICT;
    if (env->options->made_dir == NULL) {
        mark_make_again(env->room, step_index);
        return LANDFIT_GIT_MISSING;
    }
    return run_replace_made(env, step_index, attempt, counts->kept);
}

static landfit_git_status join_probe_conflict(landfit_env *env, landfit_join_try *attempt) {
    gitrun_join_order order = {&attempt->ours, &attempt->theirs, &attempt->base};
    gitrun_joined probe;
    landfit_git_status status = env->ops->join(env->context, &order, &probe);
    if (status == LANDFIT_GIT_OK) return LANDFIT_GIT_OK;
    if (status != LANDFIT_GIT_CONFLICT) return LANDFIT_GIT_ERROR;
    landfit_conflict_out out = {
        .store = plan_probe_store, .cap = sizeof plan_probe_store, .paths = plan_probe_paths,
    };
    bool cut = landfit_parse_conflicts(probe.paths, &out);
    if (cut || out.found == 0u || out.kept != out.found) return LANDFIT_GIT_CONFLICT;
    madefiles_sort(&env->room->made, plan_probe_paths, out.kept, &plan_made_answer);
    return plan_made_answer.kind == MADEFILES_ALL_MADE ? LANDFIT_GIT_OK : LANDFIT_GIT_CONFLICT;
}

static void refuse_blame_error(landfit_room *room) {
    room->fitted.content.fitted.result = LANDORDER_FITTED_REFUSED;
    room->fitted.content.fitted.with = (landorder_number){0u, 0u};
    room->fitted.content.fitted.found = 0u;
    room->fitted.content.fitted.paths = 0u;
    landfit_set_why_cstr(room, "blame join failed");
}

static void blame_shorter_stack(landfit_env *env, uint32_t step_index) {
    landfit_room *room = env->room;
    landorder_fitted *fitted = &room->fitted.content.fitted;
    fitted->result = LANDORDER_FITTED_CONFLICT_WITH_CHANGE;
    fitted->with = room->order.content.fit.change[0].change;
    for (uint32_t shorter = step_index; shorter > 1u; shorter--) {
        plan_probe.ours = room->stack_trees[shorter - 1u];
        landfit_git_status probe_status = join_probe_conflict(env, &plan_probe);
        if (probe_status == LANDFIT_GIT_ERROR) { refuse_blame_error(room); return; }
        if (probe_status == LANDFIT_GIT_OK) {
            fitted->with = room->order.content.fit.change[shorter - 1u].change;
            return;
        }
    }
}

static void blame_conflict(landfit_env *env, uint32_t step_index, const landfit_join_try *attempt) {
    landfit_room *room = env->room;
    landorder_fitted *fitted = &room->fitted.content.fitted;
    if (step_index == 0u) {
        fitted->result = LANDORDER_FITTED_CONFLICT_WITH_LATEST;
        return;
    }
    plan_probe = (landfit_join_try){.ours = room->stack_trees[0], .theirs = attempt->theirs, .base = attempt->base};
    landfit_git_status latest_status = join_probe_conflict(env, &plan_probe);
    if (latest_status == LANDFIT_GIT_ERROR) { refuse_blame_error(room); return; }
    if (latest_status == LANDFIT_GIT_CONFLICT) {
        fitted->result = LANDORDER_FITTED_CONFLICT_WITH_LATEST;
        return;
    }
    blame_shorter_stack(env, step_index);
}

static bool finish_fit_step(landfit_env *env, uint32_t step_index, const landfit_join_try *attempt) {
    landfit_room *room = env->room;
    landorder_step *step = &room->fitted.content.fitted.step[step_index];
    room->stack_trees[step_index + 1u] = attempt->joined.tree;
    landfit_fill_hex(room->tree_hex[step_index], sizeof room->tree_hex[step_index], &attempt->joined.tree);
    step->tree = core_str_from_cstr(room->tree_hex[step_index]);
    step->made = core_str_from_cstr(landfit_zero_id);
    step->built_on = LANDORDER_BUILT_ON_NOT_KNOWN;
    if (landfit_step_details(env, &attempt->ours, &attempt->joined.tree, step_index)) {
        step->protected = env->ops->run_guard(env->context, &attempt->ours, &attempt->joined.tree);
    }
    return should_make_commits(env)
               ? landfit_commit_for_step(env, step_index, &attempt->joined.tree, &room->stack_commits[step_index])
               : true;
}

void landfit_clear_conflicts(landfit_room *room) {
    room->fitted.content.fitted.found = 0u;
    room->fitted.content.fitted.paths = 0u;
    landfit_set_why_cstr(room, "");
}

static bool handle_step_conflict(landfit_env *env, uint32_t step_index, landfit_join_try *attempt) {
    landfit_room *room = env->room;
    landfit_conflict_counts counts = {0u, 0u};
    landfit_record_conflicts(room, attempt->joined.paths, &counts.found, &counts.kept);
    landfit_git_status resolved = landfit_resolve_made(env, step_index, attempt, &counts);
    if (resolved == LANDFIT_GIT_OK) {
        landfit_clear_conflicts(room);
        return finish_fit_step(env, step_index, attempt);
    }
    landfit_zero_step_ids(room, step_index);
    if (resolved == LANDFIT_GIT_ERROR) {
        room->fitted.content.fitted.result = LANDORDER_FITTED_REFUSED;
        return false;
    }
    (void)landfit_step_details(env, &attempt->ours, &attempt->joined.tree, step_index);
    if (resolved == LANDFIT_GIT_CONFLICT) blame_conflict(env, step_index, attempt);
    return false;
}

static bool prepare_step_join(landfit_env *env, uint32_t step_index) {
    landfit_room *room = env->room;
    memset(&plan_attempt, 0, sizeof plan_attempt);
    plan_attempt.ours = room->stack_trees[step_index];
    if (!gitrun_id_from(room->order.content.fit.change[step_index].commit, &plan_attempt.theirs)) {
        landfit_set_why_cstr(room, "invalid change commit");
        return false;
    }
    if (env->ops->merge_base(env->context, &room->stack_commits[0], &plan_attempt.theirs, &plan_attempt.base) !=
        LANDFIT_GIT_OK) {
        landfit_set_why_cstr(room, "no common ancestor with latest");
        return false;
    }
    return true;
}

static bool run_one_step(landfit_env *env, uint32_t step_index) {
    if (!prepare_step_join(env, step_index)) return false;
    env->room->fitted.content.fitted.steps = step_index + 1u;
    gitrun_join_order join_order = {&plan_attempt.ours, &plan_attempt.theirs, &plan_attempt.base};
    landfit_git_status status = env->ops->join(env->context, &join_order, &plan_attempt.joined);
    if (status == LANDFIT_GIT_OK) return finish_fit_step(env, step_index, &plan_attempt);
    if (status == LANDFIT_GIT_CONFLICT) return handle_step_conflict(env, step_index, &plan_attempt);
    landfit_zero_step_ids(env->room, step_index);
    landfit_set_why_cstr(env->room, "join failed");
    return false;
}

static bool order_can_run(landfit_env *env) {
    const landorder_fit *fit = &env->room->order.content.fit;
    const char *why = NULL;
    if (should_make_commits(env) && !landfit_can_mark(fit)) why = "commits need a landing number and a question";
    if (fit->changes == 0u) why = "no changes in order";
    if (why != NULL) landfit_set_why_cstr(env->room, why);
    return why == NULL;
}

bool landfit_run_stack(landfit_env *env) {
    if (!order_can_run(env) || !verify_changes_present(env)) return false;
    for (uint32_t index = 0u; index < env->room->order.content.fit.changes; index++) {
        if (!run_one_step(env, index)) return false;
    }
    env->room->fitted.content.fitted.result = LANDORDER_FITTED_FITS;
    return true;
}

static bool open_latest_state(landfit_env *env) {
    landfit_room *room = env->room;
    if (!gitrun_id_from(room->order.content.fit.latest, &room->stack_commits[0])) {
        landfit_set_why_cstr(room, "invalid latest commit");
        return false;
    }
    landfit_git_status status = env->ops->tree_of(env->context, &room->stack_commits[0], &room->stack_trees[0]);
    if (status != LANDFIT_GIT_OK) {
        if (status == LANDFIT_GIT_MISSING) room->fitted.content.fitted.result = LANDORDER_FITTED_NOT_HERE;
        landfit_set_why_cstr(room, status == LANDFIT_GIT_MISSING ? "latest commit missing" : "cannot read latest commit");
        return false;
    }
    core_str_t ignored = {NULL, 0u};
    if (landfit_load_listing(env, &room->stack_trees[0], &ignored)) return landfit_load_made(env, &room->stack_trees[0]);
    landfit_set_why_cstr(room, "cannot list latest tree");
    return false;
}

static bool take_back_conflicts(const landfit_room *room, const landfit_options *options) {
    const landorder_fit *fit = &room->order.content.fit;
    return options->take_back != 0u && fit->make == LANDORDER_MAKE_TAKING_BACK && fit->undoes != 0u &&
           options->take_back != fit->undoes;
}

static bool run_order(landfit_env *env) {
    if (take_back_conflicts(env->room, env->options)) {
        landfit_set_why_cstr(env->room, "conflicting take-back numbers");
        return false;
    }
    if (!open_latest_state(env)) return false;
    bool take_back = env->options->take_back != 0u || env->room->order.content.fit.make == LANDORDER_MAKE_TAKING_BACK;
    return take_back ? landfit_run_take_back(env) : landfit_run_stack(env);
}

static void drop_steps_without_answer(landorder_fitted *fitted) {
    if (fitted->result == LANDORDER_FITTED_REFUSED || fitted->result == LANDORDER_FITTED_NOT_HERE) fitted->steps = 0u;
}

bool landfit_run(landfit_room *room, const landfit_options *options, const landfit_git_ops *ops, void *context) {
    landfit_init_fitted(room, options != NULL ? options->order_hex : NULL);
    if (options == NULL || ops == NULL) {
        landfit_set_why_cstr(room, "missing options");
        return false;
    }
    landfit_env env = {.room = room, .options = options, .ops = ops, .context = context};
    bool done = run_order(&env);
    drop_steps_without_answer(&room->fitted.content.fitted);
    landfit_trim_fitted_paths(room);
    return done;
}
