#include <stdio.h>
#include <string.h>

#include "lib/fmt/gitrows/gitrows.h"
#include "lib/fmt/landmark/landmark.h"
#include "lib/fmt/landorder/landorder.h"
#include "tools/landfit/src/landfit_internal.h"

const char landfit_zero_id[] = "0000000000000000000000000000000000000000";
const char landfit_zero_digest[] = "0000000000000000000000000000000000000000000000000000000000000000";

static char landfit_fit_probe[LANDORDER_STORE_BYTES];
static gitrows_listing landfit_listing_reader;
static landmark_mark landfit_step_mark;
static core_buf_t landfit_message_buf;
static core_buf_t landfit_offer_buf;
static char landfit_mark_why[LANDFIT_WHY_BYTES];

void landfit_set_why(landfit_room *room, core_str_t text) {
    size_t length = text.len > LANDORDER_WHY_BYTES ? LANDORDER_WHY_BYTES : text.len;
    if (length > 0u) {
        memcpy(room->why_store, text.ptr, length);
    }
    room->why_store[length] = '\0';
    room->fitted.content.fitted.why = (core_str_t){room->why_store, length};
}

void landfit_set_why_cstr(landfit_room *room, const char *text) {
    landfit_set_why(room, core_str_from_cstr(text));
}

void landfit_fill_hex(char *slot, size_t cap, const gitrun_id *value) {
    if (cap < GITRUN_ID_BYTES + 1u) {
        return;
    }
    memcpy(slot, value->hex, GITRUN_ID_BYTES);
    slot[GITRUN_ID_BYTES] = '\0';
}

void landfit_zero_step_ids(landfit_room *room, uint32_t index) {
    landorder_step *step = &room->fitted.content.fitted.step[index];
    step->tree = core_str_from_cstr(landfit_zero_id);
    step->made = core_str_from_cstr(landfit_zero_id);
    if (step->built_on == 0u) {
        step->built_on = LANDORDER_BUILT_ON_NOT_KNOWN;
    }
    if (step->layout == 0u) {
        step->layout = LANDORDER_LAYOUT_NOT_KNOWN;
    }
    if (step->protected == 0u) {
        step->protected = LANDORDER_PROTECTED_NOT_KNOWN;
    }
}

void landfit_copy_order_hex(landfit_room *room, const char *order_hex) {
    if (order_hex != NULL && strlen(order_hex) == LANDFIT_DIGEST_HEX) {
        memcpy(room->order_hex, order_hex, LANDFIT_DIGEST_HEX);
        room->order_hex[LANDFIT_DIGEST_HEX] = '\0';
    } else {
        memcpy(room->order_hex, landfit_zero_digest, LANDFIT_DIGEST_HEX + 1u);
    }
    room->fitted.content.fitted.order = (core_str_t){room->order_hex, LANDFIT_DIGEST_HEX};
}

void landfit_init_fitted(landfit_room *room, const char *order_hex) {
    memset(&room->fitted, 0, sizeof room->fitted);
    room->fitted.form = LANDORDER_FORM_FITTED;
    landfit_copy_order_hex(room, order_hex);
    room->fitted.content.fitted.result = LANDORDER_FITTED_REFUSED;
    landfit_set_why_cstr(room, "");
}

void landfit_write_refused(landfit_room *room, const char *order_hex, const char *why) {
    landfit_init_fitted(room, order_hex);
    room->fitted.content.fitted.result = LANDORDER_FITTED_REFUSED;
    landfit_set_why_cstr(room, why);
}

void landfit_trim_fitted_paths(landfit_room *room) {
    landorder_fitted *fitted = &room->fitted.content.fitted;
    core_buf_t probe;
    bool trimmed = false;
    while (fitted->paths > 0u) {
        if (core_buf_init(&probe, landfit_fit_probe, sizeof landfit_fit_probe) &&
            landorder_write(&probe, &room->fitted) == LANDORDER_FINE) {
            return;
        }
        if (!trimmed && fitted->why.len == 0u) {
            landfit_set_why_cstr(room, "conflict paths cut");
        }
        trimmed = true;
        fitted->paths -= 1u;
    }
}

static bool is_buck_path(core_str_t path, core_str_t *out_dir) {
    if (core_str_eq(path, core_str_from_cstr("BUCK"))) {
        *out_dir = core_str_from_cstr(".");
        return true;
    }
    core_str_t suffix = core_str_from_cstr("/BUCK");
    if (path.len <= suffix.len) {
        return false;
    }
    core_str_t tail = {path.ptr + path.len - suffix.len, suffix.len};
    if (!core_str_eq(tail, suffix)) {
        return false;
    }
    *out_dir = (core_str_t){path.ptr, path.len - suffix.len};
    return true;
}

bool landfit_load_listing(landfit_env *env, const gitrun_id *tree, core_str_t *out_listing) {
    landfit_room *room = env->room;
    core_str_t raw = {NULL, 0u};
    memset(&room->buck_dirs, 0, sizeof room->buck_dirs);
    if (env->ops->list_tree(env->context, tree, &raw) != LANDFIT_GIT_OK || raw.len > sizeof room->list_copy) {
        return false;
    }
    if (raw.len > 0u) memcpy(room->list_copy, raw.ptr, raw.len);
    room->list_len = raw.len;
    *out_listing = (core_str_t){room->list_copy, room->list_len};
    memset(&landfit_listing_reader, 0, sizeof landfit_listing_reader);
    core_str_t rest = *out_listing;
    gitrows_row row;
    while (gitrows_listing_next(&landfit_listing_reader, &rest, &row) == GITROWS_ROW) {
        core_str_t dir = {NULL, 0u};
        if (is_buck_path(row.path, &dir) && row.mode == GITROWS_PLAIN) (void)landfit_folder_add(&room->buck_dirs, dir);
    }
    return gitrows_listing_over(&landfit_listing_reader);
}

typedef enum table_lookup {
    TABLE_MISSING = 0,
    TABLE_PLAIN,
    TABLE_BAD
} table_lookup;

static table_lookup find_table_object(core_str_t listing, const char *table_path, gitrun_id *out_id) {
    core_str_t wanted = core_str_from_cstr(table_path);
    memset(&landfit_listing_reader, 0, sizeof landfit_listing_reader);
    core_str_t rest = listing;
    gitrows_row row;
    while (gitrows_listing_next(&landfit_listing_reader, &rest, &row) == GITROWS_ROW) {
        if (core_str_eq(row.path, wanted)) {
            if (row.mode != GITROWS_PLAIN || !gitrun_id_from(row.object, out_id)) {
                return TABLE_BAD;
            }
            return TABLE_PLAIN;
        }
    }
    return TABLE_MISSING;
}

static bool read_made_blob(landfit_env *env, const gitrun_id *blob_id) {
    landfit_room *room = env->room;
    core_str_t blob = {NULL, 0u};
    if (env->ops->read_blob(env->context, blob_id, &blob) != LANDFIT_GIT_OK || blob.len > sizeof room->made_text) {
        landfit_set_why_cstr(room, "cannot read madefiles table");
        return false;
    }
    if (blob.len > 0u) memcpy(room->made_text, blob.ptr, blob.len);
    room->made_len = blob.len;
    if (madefiles_read((core_str_t){room->made_text, room->made_len}, &room->made).fault != MADEFILES_GOOD) {
        landfit_set_why_cstr(room, "invalid madefiles table");
        return false;
    }
    return true;
}

bool landfit_load_made(landfit_env *env, const gitrun_id *latest_tree) {
    landfit_room *room = env->room;
    memset(&room->made, 0, sizeof room->made);
    const char *table_path = env->options->made_table != NULL ? env->options->made_table : "madefiles.tsv";
    gitrun_id blob_id;
    (void)latest_tree;
    table_lookup found = find_table_object((core_str_t){room->list_copy, room->list_len}, table_path, &blob_id);
    if (found == TABLE_MISSING) return true;
    if (found == TABLE_BAD) {
        landfit_set_why_cstr(room, "invalid madefiles table");
        return false;
    }
    return read_made_blob(env, &blob_id);
}

bool landfit_load_graph(landfit_env *env, core_str_t listing) {
    landfit_room *room = env->room;
    landfit_graph_reset(&room->graph);
    memset(&landfit_listing_reader, 0, sizeof landfit_listing_reader);
    core_str_t rest = listing;
    gitrows_row row;
    while (gitrows_listing_next(&landfit_listing_reader, &rest, &row) == GITROWS_ROW) {
        core_str_t dir = {NULL, 0u};
        gitrun_id blob_id;
        core_str_t blob = {NULL, 0u};
        if (!is_buck_path(row.path, &dir)) continue;
        if (row.mode != GITROWS_PLAIN || !gitrun_id_from(row.object, &blob_id) ||
            env->ops->read_blob(env->context, &blob_id, &blob) != LANDFIT_GIT_OK) {
            room->graph.complete = false;
            return false;
        }
        if (!landfit_graph_add_buck(&room->graph, dir, blob)) return false;
    }
    return gitrows_listing_over(&landfit_listing_reader) && room->graph.complete;
}

void landfit_folders_of(landfit_folder_set *set, core_str_t paths, const landfit_folder_set *buck_dirs) {
    core_str_t path = {NULL, 0u};
    while (!set->incomplete && gitrun_next_path(&paths, &path)) {
        (void)landfit_folder_add(set, landfit_nearest_buck(path, buck_dirs));
    }
}

bool landfit_step_details(landfit_env *env, const gitrun_id *before_tree, const gitrun_id *after_tree,
                          uint32_t step_index) {
    landfit_room *room = env->room;
    landorder_step *step = &room->fitted.content.fitted.step[step_index];
    core_str_t paths = {NULL, 0u};
    memset(&room->step_dirs, 0, sizeof room->step_dirs);
    room->folder_used[step_index] = 0u;
    step->protected = LANDORDER_PROTECTED_NOT_KNOWN;
    bool known = env->ops->diff_paths(env->context, before_tree, after_tree, &paths) == LANDFIT_GIT_OK;
    if (known) {
        step->layout = landfit_diff_has_layout(paths) ? LANDORDER_LAYOUT_YES : LANDORDER_LAYOUT_NO;
    } else {
        step->layout = LANDORDER_LAYOUT_NOT_KNOWN;
        room->step_dirs.incomplete = true;
    }
    landfit_folders_of(&room->step_dirs, paths, &room->buck_dirs);
    landfit_collapse_folders(&room->step_dirs, step, room->folder_out[step_index], &room->folder_used[step_index]);
    return known;
}

static void copy_bounded(char *dest, size_t cap, core_str_t source, core_str_t *out) {
    size_t length = source.len > cap - 1u ? cap - 1u : source.len;
    if (length > 0u) {
        memcpy(dest, source.ptr, length);
    }
    dest[length] = '\0';
    *out = (core_str_t){dest, length};
}

bool landfit_fill_commit_fields(landfit_room *room, landfit_commit_meta *meta) {
    core_str_t name = {NULL, 0u};
    core_str_t email = {NULL, 0u};
    if (meta->change != NULL && meta->change->author.len > 0u) {
        if (!landfit_parse_author_line(meta->change->author, &name, &email)) {
            name = meta->change->author;
            email = meta->info->author_email.len > 0u ? meta->info->author_email
                                                      : core_str_from_cstr("author@example.invalid");
        }
    } else {
        name = meta->info->author_name.len > 0u ? meta->info->author_name : core_str_from_cstr("landfit");
        email = meta->info->author_email.len > 0u ? meta->info->author_email
                                                  : core_str_from_cstr("landfit@example.invalid");
    }
    copy_bounded(room->author_store, sizeof room->author_store, name, &meta->name);
    copy_bounded(room->email_store, sizeof room->email_store, email, &meta->email);
    return meta->name.len > 0u && meta->email.len > 0u;
}

static bool has_nonzero_question(core_str_t question) {
    if (question.len != LANDFIT_DIGEST_HEX) {
        return false;
    }
    for (size_t index = 0u; index < question.len; index++) {
        if (question.ptr[index] != '0') {
            return true;
        }
    }
    return false;
}

bool landfit_can_mark(const landorder_fit *fit) {
    return fit->landing > 0u && has_nonzero_question(fit->question);
}

static void fill_step_mark(const landorder_fit *fit, uint32_t step_index) {
    landfit_step_mark.landing = fit->landing;
    landfit_step_mark.place = step_index + 1u;
    landfit_step_mark.total = fit->changes;
    landfit_step_mark.change_count = 1u;
    landfit_step_mark.changes[0].change = fit->change[step_index].change.change;
    landfit_step_mark.changes[0].version = fit->change[step_index].change.version;
    landfit_step_mark.question = fit->question;
}

static bool refuse_mark(landfit_room *room, landmark_refusal refusal) {
    (void)snprintf(landfit_mark_why, sizeof landfit_mark_why, "cannot write landing trailer: %s, line %u",
                   landmark_fault_text(refusal.fault), refusal.line);
    landfit_set_why_cstr(room, landfit_mark_why);
    return false;
}

static bool build_step_message(landfit_room *room, uint32_t step_index, core_str_t offered) {
    if (!core_buf_init(&landfit_offer_buf, room->offer_store, sizeof room->offer_store) ||
        !core_buf_init(&landfit_message_buf, room->message_store, sizeof room->message_store)) {
        return false;
    }
    landmark_refusal refusal = landmark_read_offer(offered, &landfit_step_mark, &landfit_offer_buf);
    if (refusal.fault != LANDMARK_FINE) return refuse_mark(room, refusal);
    fill_step_mark(&room->order.content.fit, step_index);
    refusal = landmark_write(core_buf_str(&landfit_offer_buf), &landfit_step_mark, &landfit_message_buf);
    return refusal.fault == LANDMARK_FINE || refuse_mark(room, refusal);
}

static bool write_step_commit(landfit_env *env, uint32_t step_index, const landfit_commit_meta *meta,
                              const gitrun_commit_order *base_order) {
    gitrun_commit_order order = *base_order;
    order.person = meta->name;
    order.address = meta->email;
    order.message = core_buf_str(&landfit_message_buf);
    gitrun_id made_id;
    if (env->ops->make_commit(env->context, &order, &made_id) != LANDFIT_GIT_OK) {
        landfit_set_why_cstr(env->room, "cannot make commit");
        return false;
    }
    env->room->stack_commits[step_index + 1u] = made_id;
    landfit_fill_hex(env->room->made_hex[step_index], sizeof env->room->made_hex[step_index], &made_id);
    env->room->fitted.content.fitted.step[step_index].made = core_str_from_cstr(env->room->made_hex[step_index]);
    return true;
}

bool landfit_commit_for_step(landfit_env *env, uint32_t step_index, const gitrun_id *tree,
                             const gitrun_id *parent) {
    const landorder_fit *fit = &env->room->order.content.fit;
    gitrun_id change_id;
    landfit_commit_info info;
    if (!gitrun_id_from(fit->change[step_index].commit, &change_id) ||
        env->ops->read_commit(env->context, &change_id, &info) != LANDFIT_GIT_OK) {
        landfit_set_why_cstr(env->room, "cannot read change commit");
        return false;
    }
    landfit_commit_meta meta = {.change = &fit->change[step_index], .info = &info};
    if (!landfit_fill_commit_fields(env->room, &meta)) {
        landfit_set_why_cstr(env->room, "invalid author");
        return false;
    }
    if (!build_step_message(env->room, step_index, info.message)) return false;
    gitrun_commit_order order = {.tree = tree, .parent = parent, .seconds = fit->time};
    return write_step_commit(env, step_index, &meta, &order);
}

void landfit_record_conflicts(landfit_room *room, core_str_t raw, uint32_t *found, uint32_t *kept) {
    landorder_fitted *fitted = &room->fitted.content.fitted;
    bool cut = landfit_collect_conflicts(raw, room, found, kept);
    fitted->found = *found;
    fitted->paths = *kept;
    for (uint32_t index = 0u; index < *kept; index++) {
        fitted->path[index].path = room->conflict_paths[index];
    }
    if (*found > LANDORDER_PATHS) {
        landfit_set_why_cstr(room, "cut at 512 paths");
    } else if (cut) {
        landfit_set_why_cstr(room, "conflict paths cut");
    }
}
