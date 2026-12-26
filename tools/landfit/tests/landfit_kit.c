#include <stdio.h>
#include <string.h>

#include "tools/landfit/tests/landfit_kit.h"

const char landfit_kit_digest[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

void landfit_kit_make_id(uint32_t number, char tag, gitrun_id *out) {
    char digits[9];
    memset(out->hex, '0', GITRUN_ID_BYTES);
    out->hex[GITRUN_ID_BYTES] = '\0';
    out->hex[0] = tag;
    (void)snprintf(digits, sizeof digits, "%08x", number);
    memcpy(out->hex + GITRUN_ID_BYTES - 8u, digits, 8u);
}

void landfit_kit_fake_reset(landfit_kit_fake *fake) {
    memset(fake, 0, sizeof *fake);
    fake->guard_answer = LANDORDER_PROTECTED_NOT_KNOWN;
    fake->replace_ok = true;
    landfit_kit_make_id(999u, 'b', &fake->made_blob_id);
}

void landfit_kit_add_commit(landfit_kit_fake *fake, const landfit_kit_commit *entry) {
    if (fake->commit_count < LANDFIT_KIT_COMMITS) {
        fake->commits[fake->commit_count] = *entry;
        fake->commit_count += 1u;
    }
}

void landfit_kit_add_buck(landfit_kit_fake *fake, uint32_t number, const char *text) {
    if (fake->buck_count >= 8u) {
        return;
    }
    landfit_kit_make_id(number, 'd', &fake->buck_ids[fake->buck_count]);
    (void)snprintf(fake->buck_texts[fake->buck_count], sizeof fake->buck_texts[0], "%s", text);
    fake->buck_count += 1u;
}

static const landfit_kit_commit *find_by_commit(const landfit_kit_fake *fake, const gitrun_id *ident) {
    for (uint32_t index = 0u; index < fake->commit_count; index++) {
        if (fake->commits[index].present && strcmp(fake->commits[index].commit.hex, ident->hex) == 0) {
            return &fake->commits[index];
        }
    }
    return NULL;
}

static const landfit_kit_commit *find_by_tree(const landfit_kit_fake *fake, const gitrun_id *ident) {
    for (uint32_t index = 0u; index < fake->commit_count; index++) {
        if (fake->commits[index].present && strcmp(fake->commits[index].tree.hex, ident->hex) == 0) {
            return &fake->commits[index];
        }
    }
    return NULL;
}

static landfit_git_status fake_tree_of(void *context, const gitrun_id *object, gitrun_id *tree) {
    const landfit_kit_commit *found = find_by_commit(context, object);
    if (found == NULL) {
        return LANDFIT_GIT_MISSING;
    }
    *tree = found->tree;
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_read_commit(void *context, const gitrun_id *commit, landfit_commit_info *info) {
    const landfit_kit_commit *found = find_by_commit(context, commit);
    if (found == NULL) {
        return LANDFIT_GIT_MISSING;
    }
    memset(info, 0, sizeof *info);
    info->tree = found->tree;
    info->parent = found->parent;
    info->parent_count = found->parent_count;
    info->author_name = core_str_from_cstr(found->author != NULL ? found->author : "Ann");
    info->author_email = core_str_from_cstr(found->email != NULL ? found->email : "ann@example.invalid");
    info->message = core_str_from_cstr(found->message != NULL ? found->message : "change\n");
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_merge_base(void *context, const gitrun_id *first, const gitrun_id *second,
                                          gitrun_id *base) {
    (void)context;
    (void)second;
    *base = *first;
    return LANDFIT_GIT_OK;
}

static bool has_conflict_file(landfit_kit_fake *fake, const landfit_kit_commit *ours,
                              const landfit_kit_commit *theirs, size_t *used) {
    *used = 0u;
    for (uint32_t right = 0u; right < theirs->file_count; right++) {
        for (uint32_t left = 0u; left < ours->file_count; left++) {
            if (strcmp(ours->files[left].path, theirs->files[right].path) != 0) continue;
            if (strcmp(ours->files[left].value, theirs->files[right].value) == 0) continue;
            size_t len = strlen(theirs->files[right].path);
            if (*used + len + 1u <= sizeof fake->conflict_buf) {
                memcpy(fake->conflict_buf + *used, theirs->files[right].path, len);
                fake->conflict_buf[*used + len] = '\0';
                *used += len + 1u;
            }
        }
    }
    return *used > 0u;
}

static void merge_files_into(landfit_kit_commit *dest, const landfit_kit_commit *ours,
                             const landfit_kit_commit *theirs) {
    dest->file_count = ours->file_count;
    memcpy(dest->files, ours->files, sizeof ours->files);
    for (uint32_t right = 0u; right < theirs->file_count; right++) {
        bool exists = false;
        for (uint32_t left = 0u; left < dest->file_count; left++) {
            if (strcmp(dest->files[left].path, theirs->files[right].path) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists && dest->file_count < LANDFIT_KIT_FILES) {
            dest->files[dest->file_count] = theirs->files[right];
            dest->file_count += 1u;
        }
    }
}

static landfit_git_status fake_join(void *context, const gitrun_join_order *order, gitrun_joined *joined) {
    landfit_kit_fake *fake = context;
    fake->last_theirs = *order->theirs;
    fake->last_base = *order->ancestor;
    const landfit_kit_commit *ours = find_by_tree(fake, order->ours);
    if (ours == NULL) ours = find_by_commit(fake, order->ours);
    const landfit_kit_commit *theirs = find_by_commit(fake, order->theirs);
    if (ours == NULL || theirs == NULL) return LANDFIT_GIT_ERROR;
    fake->tree_counter += 1u;
    landfit_kit_make_id(fake->tree_counter, 'e', &joined->tree);
    if (fake->conflict_override != NULL) {
        joined->paths = (core_str_t){fake->conflict_override, fake->conflict_override_len};
        return LANDFIT_GIT_CONFLICT;
    }
    size_t used = 0u;
    if (has_conflict_file(fake, ours, theirs, &used)) {
        joined->paths = (core_str_t){fake->conflict_buf, used};
        return LANDFIT_GIT_CONFLICT;
    }
    if (fake->commit_count < LANDFIT_KIT_COMMITS) {
        landfit_kit_commit *merged = &fake->commits[fake->commit_count++];
        memset(merged, 0, sizeof *merged);
        merged->present = true;
        merged->tree = joined->tree;
        merged->commit = joined->tree;
        merge_files_into(merged, ours, theirs);
    }
    joined->paths = (core_str_t){NULL, 0u};
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_diff_paths(void *context, const gitrun_id *from, const gitrun_id *into,
                                          core_str_t *paths) {
    landfit_kit_fake *fake = context;
    const landfit_kit_commit *target = find_by_commit(fake, into);
    if (target == NULL) {
        target = find_by_tree(fake, into);
    }
    (void)from;
    if (target != NULL && target->diff_override != NULL) {
        *paths = (core_str_t){target->diff_override, target->diff_override_len};
        return LANDFIT_GIT_OK;
    }
    size_t used = 0u;
    if (target != NULL) {
        for (uint32_t index = 0u; index < target->file_count; index++) {
            size_t len = strlen(target->files[index].path);
            if (used + len + 1u <= sizeof fake->diff_buf) {
                memcpy(fake->diff_buf + used, target->files[index].path, len);
                fake->diff_buf[used + len] = '\0';
                used += len + 1u;
            }
        }
    }
    *paths = (core_str_t){fake->diff_buf, used};
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_list_tree(void *context, const gitrun_id *tree, core_str_t *listing) {
    landfit_kit_fake *fake = context;
    (void)tree;
    if (fake->listing == NULL) {
        *listing = (core_str_t){"", 0u};
    } else {
        *listing = (core_str_t){fake->listing, fake->listing_len};
    }
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_read_blob(void *context, const gitrun_id *object, core_str_t *bytes) {
    landfit_kit_fake *fake = context;
    if (strcmp(object->hex, fake->made_blob_id.hex) == 0 && fake->made_table != NULL) {
        *bytes = core_str_from_cstr(fake->made_table);
        return LANDFIT_GIT_OK;
    }
    for (uint32_t index = 0u; index < fake->buck_count; index++) {
        if (strcmp(object->hex, fake->buck_ids[index].hex) == 0) {
            *bytes = core_str_from_cstr(fake->buck_texts[index]);
            return LANDFIT_GIT_OK;
        }
    }
    return LANDFIT_GIT_MISSING;
}

static void keep_text(char *slot, size_t cap, core_str_t text) {
    size_t length = text.len < cap ? text.len : cap - 1u;
    memcpy(slot, text.ptr, length);
    slot[length] = '\0';
}

static landfit_git_status fake_make_commit(void *context, const gitrun_commit_order *order, gitrun_id *commit) {
    landfit_kit_fake *fake = context;
    if (fake->commit_counter < LANDFIT_KIT_MADE) {
        landfit_kit_made *made = &fake->made[fake->commit_counter];
        made->tree = *order->tree;
        made->parent = *order->parent;
        made->seconds = order->seconds;
        keep_text(made->person, sizeof made->person, order->person);
        keep_text(made->address, sizeof made->address, order->address);
        keep_text(made->message, sizeof made->message, order->message);
    }
    fake->commit_counter += 1u;
    landfit_kit_make_id(fake->commit_counter, 'f', commit);
    return LANDFIT_GIT_OK;
}

static landfit_git_status fake_replace_made(void *context, const gitrun_id *tree, landfit_made_batch *batch,
                                            gitrun_id *out_tree) {
    landfit_kit_fake *fake = context;
    (void)tree;
    if (fake->replace_missing) {
        batch->failed_reason = core_str_from_cstr("missing made file");
        return LANDFIT_GIT_MISSING;
    }
    if (!fake->replace_ok) {
        batch->failed_reason = core_str_from_cstr("unsafe made file");
        return LANDFIT_GIT_ERROR;
    }
    fake->tree_counter += 1u;
    landfit_kit_make_id(fake->tree_counter, 'e', out_tree);
    if (fake->commit_count < LANDFIT_KIT_COMMITS) {
        landfit_kit_commit *entry = &fake->commits[fake->commit_count];
        memset(entry, 0, sizeof *entry);
        entry->present = true;
        entry->tree = *out_tree;
        entry->commit = *out_tree;
        fake->commit_count += 1u;
    }
    return LANDFIT_GIT_OK;
}

static uint32_t fake_run_guard(void *context, const gitrun_id *before, const gitrun_id *after) {
    landfit_kit_fake *fake = context;
    (void)before;
    (void)after;
    fake->guard_calls += 1u;
    return fake->guard_answer;
}

static const landfit_git_ops fake_ops = {
    .tree_of = fake_tree_of,
    .read_commit = fake_read_commit,
    .merge_base = fake_merge_base,
    .join = fake_join,
    .diff_paths = fake_diff_paths,
    .list_tree = fake_list_tree,
    .read_blob = fake_read_blob,
    .make_commit = fake_make_commit,
    .replace_made = fake_replace_made,
    .run_guard = fake_run_guard,
};

const landfit_git_ops *landfit_kit_fake_ops(void) {
    return &fake_ops;
}

void landfit_kit_setup_order(landfit_room *room, const gitrun_id *latest, uint32_t changes) {
    memset(room, 0, sizeof *room);
    room->order.form = LANDORDER_FORM_FIT;
    room->order.content.fit.repository = core_str_from_cstr("/tmp/fake.git");
    room->order.content.fit.latest = (core_str_t){latest->hex, GITRUN_ID_BYTES};
    room->order.content.fit.make = LANDORDER_MAKE_TREES;
    room->order.content.fit.landing = 42u;
    room->order.content.fit.time = 1700000000ULL;
    room->order.content.fit.question = core_str_from_cstr(landfit_kit_digest);
    room->order.content.fit.changes = changes;
}

void landfit_kit_set_change(landfit_room *room, uint32_t index, uint32_t number, const gitrun_id *commit) {
    landorder_change *change = &room->order.content.fit.change[index];
    change->change.change = number;
    change->change.version = 1u;
    change->commit = (core_str_t){commit->hex, GITRUN_ID_BYTES};
    change->author = core_str_from_cstr("");
    change->message = core_str_from_cstr("");
}
