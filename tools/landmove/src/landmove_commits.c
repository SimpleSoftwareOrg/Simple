#include <string.h>

#include "tools/landmove/src/landmove_internal.h"

static bool git_silent(landmove_env *env) {
    return landmove_end(env->room, LANDORDER_MOVED_NOT_DONE, "git: cannot read a commit of the landing");
}

static bool read_mark(landmove_env *env, const gitrun_id *commit, landfit_commit_info *info) {
    landmove_room *room = env->room;
    if (env->ops->objects->read_commit(env->context, commit, info) != LANDFIT_GIT_OK) return git_silent(env);
    if (info->parent_count != 1u) return landmove_no_commit(room, commit, "it has not exactly one parent");
    landmark_refusal refusal = landmark_read(info->message, &room->mark);
    return refusal.fault == LANDMARK_FINE || landmove_no_commit(room, commit, landmark_fault_text(refusal.fault));
}

static const char *wrong_lines(const landmove_room *room, uint32_t place) {
    const landmark_mark *mark = &room->mark;
    if (!core_str_eq(mark->question, core_str_from_cstr(room->question_hex))) return "it names another question";
    if (mark->place != place || mark->total != room->step_count) return "it has another place in the landing";
    if (mark->change_count != 1u) return "it stands for more than one change";
    if (mark->break_count != 0u) return "it says that folders may break, and that is not moved here";
    return NULL;
}

static bool take_step(landmove_room *room, const gitrun_id *commit, const landfit_commit_info *info, uint32_t place) {
    landmove_step *step = &room->steps[place - 1u];
    const char *wrong = wrong_lines(room, place);
    if (wrong != NULL) return landmove_no_commit(room, commit, wrong);
    if (room->mark.takes_back != 0u) return landmove_no(room, LANDMOVE_WONT_NOT_THAT_UNDOING, "a landing that takes one back is not moved here");
    memset(step, 0, sizeof *step);
    step->commit = *commit;
    step->tree = info->tree;
    step->parent = info->parent;
    step->change = (landorder_number){room->mark.changes[0].change, room->mark.changes[0].version};
    return true;
}

static bool number_is_new(landmove_env *env) {
    uint32_t newest = 0u;
    if (env->ops->newest(env->context, &env->room->old_id, &newest) != LANDFIT_GIT_OK) {
        return landmove_end(env->room, LANDORDER_MOVED_NOT_DONE, "git: cannot read the landings on the line");
    }
    if (env->room->mark.landing > newest) return true;
    return landmove_no_commit(env->room, &env->room->new_id, "the number of its landing was there before");
}

static bool walk_down(landmove_env *env, landfit_commit_info *info) {
    landmove_room *room = env->room;
    uint32_t landing = room->mark.landing;
    for (uint32_t place = room->step_count; place > 0u; place--) {
        gitrun_id commit = place == room->step_count ? room->new_id : room->steps[place].parent;
        if (!read_mark(env, &commit, info)) return false;
        if (room->mark.landing != landing) return landmove_no_commit(room, &commit, "it belongs to another landing");
        if (!take_step(room, &commit, info, place)) return false;
    }
    if (landmove_same_id(&room->steps[0].parent, &room->old_id)) return true;
    return landmove_no(room, LANDMOVE_WONT_ELSEWHERE, "the commits of the landing do not begin at the old commit");
}

bool landmove_walk(landmove_env *env) {
    landfit_commit_info info;
    if (!read_mark(env, &env->room->new_id, &info) || !number_is_new(env)) return false;
    if (env->room->mark.total > LANDMOVE_STEPS) return landmove_no_commit(env->room, &env->room->new_id, "its landing has more than 16 commits");
    env->room->step_count = env->room->mark.total;
    return walk_down(env, &info);
}

static bool write_message(landmove_room *room, core_str_t offered, uint32_t index) {
    core_buf_t author;
    core_buf_t whole;
    uint32_t landing = room->mark.landing;
    (void)core_buf_init(&author, room->offered, sizeof room->offered);
    (void)core_buf_init(&whole, room->message, sizeof room->message);
    if (landmark_read_offer(offered, &room->mark, &author).fault != LANDMARK_FINE) return false;
    room->mark.landing = landing;
    room->mark.place = index + 1u;
    room->mark.total = room->step_count;
    room->mark.change_count = 1u;
    room->mark.changes[0] = (landmark_change){room->steps[index].change.change, room->steps[index].change.version};
    room->mark.question = core_str_from_cstr(room->question_hex);
    return landmark_write(core_buf_str(&author), &room->mark, &whole).fault == LANDMARK_FINE;
}

static bool same_message(landmove_env *env, uint32_t index) {
    landmove_room *room = env->room;
    const landmove_step *step = &room->steps[index];
    landfit_commit_info info;
    if (env->ops->objects->read_commit(env->context, &step->agreed, &info) != LANDFIT_GIT_OK) return git_silent(env);
    bool written = write_message(room, info.message, index);
    if (env->ops->objects->read_commit(env->context, &step->commit, &info) != LANDFIT_GIT_OK) return git_silent(env);
    if (written && core_str_eq(info.message, core_str_from_cstr(room->message))) return true;
    return landmove_no_change(room, LANDMOVE_WONT_NOT_WHAT_WAS_READ, step->change, "its message is not the agreed one");
}

static bool same_content(landmove_env *env, const landmove_step *step) {
    const landfit_git_ops *objects = env->ops->objects;
    gitrun_id tree;
    gitrun_id base;
    gitrun_joined joined;
    landfit_git_status status = objects->tree_of(env->context, &step->agreed, &tree);
    if (status == LANDFIT_GIT_MISSING) return landmove_end(env->room, LANDORDER_MOVED_NOT_HERE, "an agreed commit is not here");
    if (status != LANDFIT_GIT_OK || objects->merge_base(env->context, &env->room->old_id, &step->agreed, &base) != LANDFIT_GIT_OK) return git_silent(env);
    gitrun_join_order order = {.ours = &step->parent, .theirs = &step->agreed, .ancestor = &base};
    status = objects->join(env->context, &order, &joined);
    if (status != LANDFIT_GIT_OK && status != LANDFIT_GIT_CONFLICT) return git_silent(env);
    if (status == LANDFIT_GIT_OK && landmove_same_id(&joined.tree, &step->tree)) return true;
    return landmove_no_change(env->room, LANDMOVE_WONT_NOT_WHAT_WAS_READ, step->change, "its commit does not hold what was agreed to");
}

bool landmove_join_again(landmove_env *env) {
    for (uint32_t index = 0u; index < env->room->step_count; index++) {
        if (!same_content(env, &env->room->steps[index]) || !same_message(env, index)) return false;
    }
    return true;
}
