#include <stdio.h>
#include <string.h>

#include "tools/landmove/tests/landmove_kit.h"

enum { KIT_BLOB_BEFORE = 1, KIT_BLOB_AFTER = 2 };

static bool fails(landmove_kit *kit, landmove_kit_call call) {
    if (kit->fails != call) return false;
    if (kit->fails_after == 0) return true;
    kit->fails_after--;
    return false;
}

static landmove_kit_commit *find(landmove_kit *kit, const gitrun_id *commit) {
    for (uint32_t index = 0; index < LANDMOVE_KIT_COMMITS; index++) {
        if (strcmp(kit->commits[index].commit.hex, commit->hex) == 0 && !kit->commits[index].missing) return &kit->commits[index];
    }
    return NULL;
}

static landfit_git_status kit_tree_of(void *context, const gitrun_id *commit, gitrun_id *tree) {
    landmove_kit *kit = context;
    const landmove_kit_commit *found = find(kit, commit);
    if (fails(kit, LANDMOVE_KIT_TREE)) return LANDFIT_GIT_ERROR;
    if (found == NULL) return LANDFIT_GIT_MISSING;
    *tree = kit->moves != 0 && kit->other_tree_after ? kit->commits[LANDMOVE_KIT_ASIDE].tree : found->tree;
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_read_commit(void *context, const gitrun_id *commit, landfit_commit_info *info) {
    landmove_kit *kit = context;
    const landmove_kit_commit *found = find(kit, commit);
    if (fails(kit, LANDMOVE_KIT_COMMIT) || found == NULL) return LANDFIT_GIT_ERROR;
    *info = (landfit_commit_info){.tree = found->tree, .parent = kit->commits[found->parent].commit, .parent_count = found->parent_count,
                                  .message = core_str_from_cstr(found->message)};
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_merge_base(void *context, const gitrun_id *first, const gitrun_id *second, gitrun_id *base) {
    landmove_kit *kit = context;
    if (fails(kit, LANDMOVE_KIT_BASE) || find(kit, first) != &kit->commits[LANDMOVE_KIT_OLD] || find(kit, second) == NULL) return LANDFIT_GIT_ERROR;
    *base = *first;
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_join(void *context, const gitrun_join_order *order, gitrun_joined *joined) {
    landmove_kit *kit = context;
    const landmove_kit_commit *offer = find(kit, order->theirs);
    uint32_t place = offer == &kit->commits[LANDMOVE_KIT_OFFER_ONE] ? LANDMOVE_KIT_ONE : LANDMOVE_KIT_TWO;
    if (fails(kit, LANDMOVE_KIT_JOIN)) return LANDFIT_GIT_ERROR;
    if (kit->conflict) return LANDFIT_GIT_CONFLICT;
    bool on_parent = strcmp(order->ours->hex, kit->commits[place - 1].commit.hex) == 0;
    bool from_old = strcmp(order->ancestor->hex, kit->commits[LANDMOVE_KIT_OLD].commit.hex) == 0;
    joined->tree = on_parent && from_old ? offer->tree : kit->commits[LANDMOVE_KIT_ASIDE].tree;
    if (on_parent && from_old) (void)snprintf(joined->tree.hex, sizeof joined->tree.hex, "d%039u", place);
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_read_blob(void *context, const gitrun_id *file, core_str_t *bytes) {
    landmove_kit *kit = context;
    if (fails(kit, LANDMOVE_KIT_BLOB)) return LANDFIT_GIT_ERROR;
    *bytes = core_str_from_cstr(file->hex[GITRUN_ID_BYTES - 1] == '1' ? kit->before : kit->after);
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_version(void *context, uint32_t *version) {
    landmove_kit *kit = context;
    *version = kit->version;
    return fails(kit, LANDMOVE_KIT_VERSION) ? LANDFIT_GIT_ERROR : LANDFIT_GIT_OK;
}

static landfit_git_status kit_place_of(void *context, gitrun_id *place) {
    landmove_kit *kit = context;
    if (fails(kit, LANDMOVE_KIT_PLACE)) return LANDFIT_GIT_ERROR;
    *place = kit->commits[kit->place].commit;
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_is_before(void *context, const gitrun_id *older, const gitrun_id *newer, bool *before) {
    landmove_kit *kit = context;
    const landmove_kit_commit *here = find(kit, newer);
    *before = false;
    if (fails(kit, LANDMOVE_KIT_BEFORE) || here == NULL) return LANDFIT_GIT_ERROR;
    for (uint32_t step = 0; step < LANDMOVE_KIT_COMMITS && !*before; step++) {
        *before = strcmp(here->commit.hex, older->hex) == 0;
        if (here == &kit->commits[LANDMOVE_KIT_OLD]) break;
        here = &kit->commits[here->parent];
    }
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_newest(void *context, const gitrun_id *place, uint32_t *landing) {
    landmove_kit *kit = context;
    *landing = strcmp(place->hex, kit->commits[LANDMOVE_KIT_OLD].commit.hex) == 0 ? kit->newest : kit->newest_after;
    return fails(kit, LANDMOVE_KIT_NEWEST_OF) ? LANDFIT_GIT_ERROR : LANDFIT_GIT_OK;
}

static size_t put_row(landmove_kit *kit, size_t used, const char *path) {
    int length = snprintf(kit->rows + used, sizeof kit->rows - used, ":100644 %s %040d %040d M%c%s", kit->mode_after, KIT_BLOB_BEFORE,
                          KIT_BLOB_AFTER, 0, path);
    return used + (size_t)length + 1;
}

static landfit_git_status kit_diff_rows(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *rows) {
    landmove_kit *kit = context;
    const char *path = find(kit, into) == &kit->commits[LANDMOVE_KIT_TWO] ? kit->path : "lib/other.c";
    size_t used = kit->between_others ? put_row(kit, 0, "lib/ahead.c") : 0;
    used = put_row(kit, used, path);
    if (kit->between_others) used = put_row(kit, used, "lib/zebra.c");
    if (kit->half_a_row) used -= strlen(path) + 1;
    *rows = (core_str_t){kit->rows, used};
    return fails(kit, LANDMOVE_KIT_ROWS) || find(kit, from) == NULL ? LANDFIT_GIT_ERROR : LANDFIT_GIT_OK;
}

static landfit_git_status kit_file_at(void *context, const gitrun_id *tree, const char *path, core_str_t *bytes) {
    landmove_kit *kit = context;
    bool known = strcmp(tree->hex, kit->commits[LANDMOVE_KIT_OLD].tree.hex) == 0 && strcmp(path, "list.tsv") == 0;
    if (!known || fails(kit, LANDMOVE_KIT_LIST)) return LANDFIT_GIT_ERROR;
    if (kit->list == NULL) return LANDFIT_GIT_MISSING;
    *bytes = core_str_from_cstr(kit->list);
    return LANDFIT_GIT_OK;
}

static landfit_git_status kit_move(void *context, const gitrun_id *from, const gitrun_id *into) {
    landmove_kit *kit = context;
    bool right = strcmp(from->hex, kit->commits[kit->place].commit.hex) == 0 && find(kit, into) == &kit->commits[LANDMOVE_KIT_TWO];
    kit->moves++;
    if (kit->git_is_locked) return LANDFIT_GIT_CONFLICT;
    kit->place = kit->place_after;
    return right && !kit->move_says_no ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

const landmove_git_ops *landmove_kit_ops(void) {
    static const landfit_git_ops objects = {
        .tree_of = kit_tree_of, .read_commit = kit_read_commit, .merge_base = kit_merge_base, .join = kit_join, .read_blob = kit_read_blob,
    };
    static const landmove_git_ops ops = {
        .objects = &objects, .version = kit_version, .place_of = kit_place_of, .is_before = kit_is_before, .newest = kit_newest,
        .diff_rows = kit_diff_rows, .file_at = kit_file_at, .move = kit_move,
    };
    return &ops;
}
