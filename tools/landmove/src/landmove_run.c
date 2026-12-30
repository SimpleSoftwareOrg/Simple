#include <stdio.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/landmove/src/landmove_internal.h"

static bool git_silent(landmove_env *env, const char *text) {
    return landmove_end(env->room, LANDORDER_MOVED_NOT_DONE, text);
}

static void close_answer(landmove_room *room, uint32_t landing) {
    landorder_moved *moved = &room->answer.content.moved;
    room->answer.form = LANDORDER_FORM_MOVED;
    moved->order = core_str_from_cstr(room->order_hex);
    moved->commit = core_str_from_cstr(room->place.hex);
    moved->landing = landing;
    moved->why = core_str_from_cstr(room->why);
}

static void begin_answer(landmove_room *room) {
    memset(&room->answer, 0, sizeof room->answer);
    memset(room->place.hex, '0', GITRUN_ID_BYTES);
    room->place.hex[GITRUN_ID_BYTES] = '\0';
    room->place_known = false;
    room->why[0] = '\0';
}

static bool is_a_place(core_str_t repository) {
    return repository.len >= 2u && repository.len <= GITRUN_PATH_BYTES && repository.ptr[0] == '/';
}

bool landmove_read(landmove_room *room, core_str_t text) {
    uint8_t digest[SHA256_BYTES];
    char said[LANDMOVE_DIGEST_HEX * 2];
    if (!sha256_of(text.ptr, text.len, digest)) return false;
    landmove_hex(room->order_hex, digest);
    begin_answer(room);
    landorder_refusal refusal = landorder_read(&room->order, LANDORDER_FORM_MOVE, text);
    if (refusal.fault != LANDORDER_FINE) {
        (void)snprintf(said, sizeof said, "line %u: %s", refusal.line, landorder_fault_text(refusal.fault));
        (void)landmove_no(room, LANDMOVE_WONT_ORDER_TEXT, said);
    } else if (!is_a_place(room->order.content.move.repository)) {
        (void)landmove_no(room, LANDMOVE_WONT_ORDER_TEXT, "the repository is no path from / of at most 1000 bytes");
    }
    close_answer(room, 0u);
    return true;
}

static bool look_at_git(landmove_env *env) {
    char said[LANDMOVE_DIGEST_HEX * 2];
    uint32_t version = 0u;
    if (env->ops->version(env->context, &version) != LANDFIT_GIT_OK) return git_silent(env, "git: it does not say its version");
    if (version < LANDMOVE_GIT_LEAST) {
        (void)snprintf(said, sizeof said, "git: version %u.%u is older than 2.45", version / LANDMOVE_VERSION_PART, version % LANDMOVE_VERSION_PART);
        return git_silent(env, said);
    }
    if (env->ops->place_of(env->context, &env->room->place) != LANDFIT_GIT_OK) return git_silent(env, "git: cannot read the line latest");
    env->room->place_known = true;
    return true;
}

static bool is_in_scope(landmove_env *env) {
    const landorder_move *move = &env->room->order.content.move;
    if (move->moves != LANDORDER_MOVES_LATEST) return landmove_no(env->room, LANDMOVE_WONT_ORDER_TEXT, "only the line latest is moved here");
    if (move->reds != 0u) return landmove_no(env->room, LANDMOVE_WONT_CLEARED_REDS, "a landing with cleared reds is not moved here");
    return true;
}

static bool take_commit(landmove_env *env, core_str_t hex, gitrun_id *commit, gitrun_id *tree) {
    if (!gitrun_id_from(hex, commit)) return landmove_no(env->room, LANDMOVE_WONT_ORDER_TEXT, "an id is not an id");
    landfit_git_status status = env->ops->objects->tree_of(env->context, commit, tree);
    if (status == LANDFIT_GIT_OK) return true;
    if (status == LANDFIT_GIT_MISSING) return landmove_end(env->room, LANDORDER_MOVED_NOT_HERE, "a commit of the order is not here");
    return git_silent(env, "git: cannot read a commit of the order");
}

static bool goes_forward(landmove_env *env) {
    landmove_room *room = env->room;
    bool before = false;
    if (env->ops->is_before(env->context, &room->old_id, &room->new_id, &before) != LANDFIT_GIT_OK) {
        return git_silent(env, "git: cannot compare the old and the new commit");
    }
    if (before && !landmove_same_id(&room->old_id, &room->new_id)) return true;
    return landmove_no(room, LANDMOVE_WONT_ELSEWHERE, "the new commit does not follow the old one");
}

static bool is_still_there(landmove_env *env) {
    landmove_room *room = env->room;
    bool done = false;
    if (env->ops->is_before(env->context, &room->new_id, &room->place, &done) != LANDFIT_GIT_OK) {
        return git_silent(env, "git: cannot compare the new commit and the line");
    }
    if (done) return landmove_end(room, LANDORDER_MOVED_WAS_DONE, "");
    if (landmove_same_id(&room->place, &room->old_id)) return true;
    return landmove_end(room, LANDORDER_MOVED_MOVED_BY_OTHER, "the line is not at the old commit and does not hold the new one");
}

static bool look_at_commits(landmove_env *env) {
    landmove_room *room = env->room;
    const landorder_move *move = &room->order.content.move;
    return take_commit(env, move->old, &room->old_id, &room->old_tree) && take_commit(env, move->new, &room->new_id, &room->new_tree)
        && goes_forward(env) && is_still_there(env);
}

static bool tree_is_proven(landmove_env *env) {
    landmove_room *room = env->room;
    gitrun_id tree;
    if (env->ops->objects->tree_of(env->context, &room->new_id, &tree) != LANDFIT_GIT_OK) return false;
    if (landmove_same_id(&tree, &room->new_tree)) {
        (void)landmove_end(room, LANDORDER_MOVED_MOVED, "");
    } else {
        (void)landmove_end(room, LANDORDER_MOVED_STOP_THE_LINE, "the tree on the line is not the proven one");
    }
    return true;
}

static bool move_line(landmove_env *env) {
    landmove_room *room = env->room;
    bool holds = false;
    landfit_git_status said = env->ops->move(env->context, &room->old_id, &room->new_id);
    if (env->ops->place_of(env->context, &room->place) != LANDFIT_GIT_OK) return false;
    if (env->ops->is_before(env->context, &room->new_id, &room->place, &holds) != LANDFIT_GIT_OK) return false;
    if (holds) return tree_is_proven(env);
    if (said == LANDFIT_GIT_OK) {
        (void)landmove_end(room, LANDORDER_MOVED_STOP_THE_LINE, "git moved the line, and the line does not hold the new commit");
    } else if (landmove_same_id(&room->place, &room->old_id)) {
        (void)git_silent(env, said == LANDFIT_GIT_CONFLICT ? "git-lock: a lock of git is in the way" : "git: it did not move the line");
    } else {
        (void)landmove_end(room, LANDORDER_MOVED_MOVED_BY_OTHER, "somebody else moved the line first");
    }
    return true;
}

static bool all_is_right(landmove_env *env) {
    static bool (*const looks[])(landmove_env *) = {
        look_at_git, is_in_scope, look_at_commits, landmove_prove, landmove_walk, landmove_agreed, landmove_join_again, landmove_guarded,
    };
    for (size_t index = 0u; index < sizeof looks / sizeof looks[0]; index++) {
        if (!looks[index](env)) return false;
    }
    return true;
}

bool landmove_run(landmove_room *room, const landmove_git_ops *ops, void *context) {
    landmove_env env = {.room = room, .ops = ops, .context = context};
    uint32_t landing = 0u;
    if (room->answer.content.moved.result != 0u) return true;
    if (all_is_right(&env) && !move_line(&env)) return false;
    if (room->place_known && ops->newest(context, &room->place, &landing) != LANDFIT_GIT_OK) return false;
    close_answer(room, landing);
    return true;
}
