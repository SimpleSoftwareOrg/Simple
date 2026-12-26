#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/tests/landfit_kit.h"

enum { LIMIT_LONG = 245, LIMIT_ROW = 65, LIMIT_DIFF = 131072, LIMIT_TABLE = 68097 };

static landfit_room limit_room;
static landfit_kit_fake limit_fake;
static landfit_kit_commit limit_entry;
static landfit_git_ops limit_ops;
static char limit_listing[LANDFIT_LIST_BYTES + 1];
static size_t limit_used;
static char limit_diff[LIMIT_DIFF];
static char limit_table[LIMIT_TABLE];
static char limit_target[MADEFILES_TARGET_MOST + 1];
static char limit_written[LANDORDER_STORE_BYTES];
static char limit_long_name[LIMIT_LONG + 1];
static char limit_long_path[LIMIT_LONG + 8];
static const char limit_buck[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"pkg\", srcs = [\"x.c\"])\n";

static void put_row(const char *path, size_t length) {
    (void)snprintf(limit_listing + limit_used, LIMIT_ROW, "100644 blob %s %7u\t", limit_fake.buck_ids[0].hex, 1u);
    limit_used += strlen(limit_listing + limit_used);
    memcpy(limit_listing + limit_used, path, length);
    limit_used += length;
    limit_listing[limit_used] = '\0';
    limit_used += 1u;
    limit_fake.listing = limit_listing;
    limit_fake.listing_len = limit_used;
}

static void put_changed(uint32_t number, const char *path) {
    memset(&limit_entry, 0, sizeof limit_entry);
    landfit_kit_make_id(number, 'a', &limit_entry.commit);
    landfit_kit_make_id(number, 'b', &limit_entry.tree);
    if (number > 1u) landfit_kit_make_id(number - 1u, 'a', &limit_entry.parent);
    limit_entry.present = true;
    limit_entry.parent_count = number > 1u ? 1u : 0u;
    limit_entry.files[0] = (landfit_kit_file){path, "same"};
    limit_entry.file_count = 1u;
    if (number == 2u) {
        limit_entry.message = "First\n\nLanding: 10 1/1\nLanding-change: 1.1\nLanding-question: sha256:"
                              "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
    }
    if (number == 3u) {
        limit_entry.message = "Second\n\nLanding: 11 1/1\nLanding-change: 2.1\nLanding-question: sha256:"
                              "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
    }
    landfit_kit_add_commit(&limit_fake, &limit_entry);
}

static void start_limit(const char *first_buck) {
    landfit_kit_fake_reset(&limit_fake);
    landfit_kit_add_buck(&limit_fake, 1u, limit_buck);
    landfit_kit_add_buck(&limit_fake, 2u, first_buck);
    limit_ops = *landfit_kit_fake_ops();
    limit_used = 0u;
}

static const landorder_step *take_back_ten(const char *undone, const char *later) {
    landfit_options options = {.take_back = 10u};
    put_changed(1u, "notes.txt");
    put_changed(2u, undone);
    put_changed(3u, later);
    landfit_kit_setup_order(&limit_room, &limit_fake.commits[2].commit, 0u);
    (void)landfit_run(&limit_room, &options, &limit_ops, &limit_fake);
    return &limit_room.fitted.content.fitted.step[0];
}

static const landorder_fitted *fit_one(const char *diff, size_t length) {
    landfit_options options = {.make_commits = false};
    put_changed(1u, "notes.txt");
    put_changed(2u, "notes.txt");
    landfit_kit_setup_order(&limit_room, &limit_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&limit_room, 0u, 1u, &limit_fake.commits[1].commit);
    memset(&limit_entry, 0, sizeof limit_entry);
    limit_entry.present = true;
    landfit_kit_make_id(limit_fake.tree_counter + 1u, 'e', &limit_entry.commit);
    limit_entry.tree = limit_entry.commit;
    limit_entry.diff_override = diff;
    limit_entry.diff_override_len = length;
    landfit_kit_add_commit(&limit_fake, &limit_entry);
    (void)landfit_run(&limit_room, &options, &limit_ops, &limit_fake);
    return &limit_room.fitted.content.fitted;
}

static bool folder_is(const landorder_step *step, uint32_t index, const char *name) {
    return index < step->folders && core_str_eq(step->folder[index].folder, core_str_from_cstr(name));
}

static void fill_listing(size_t total) {
    char path[256];
    memset(path, 'n', sizeof path);
    size_t whole = 100u + 62u;
    while (total - limit_used >= whole * 2u) put_row(path, 100u);
    put_row(path, total - limit_used - 62u);
}

static void a_listing_at_the_limit_is_read_and_one_byte_more_is_refused(ctest_t *test) {
    start_limit(limit_buck);
    fill_listing(LANDFIT_LIST_BYTES);
    CHECK_EQ_U64(test, limit_used, LANDFIT_LIST_BYTES);
    CHECK_EQ_U64(test, fit_one("notes.txt", sizeof "notes.txt")->result, LANDORDER_FITTED_FITS);
    start_limit(limit_buck);
    fill_listing(LANDFIT_LIST_BYTES + 1u);
    const landorder_fitted *fitted = fit_one("notes.txt", sizeof "notes.txt");
    CHECK_EQ_U64(test, fitted->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(fitted->why, core_str_from_cstr("cannot list latest tree")));
}

static void put_packages(uint32_t count) {
    char path[32];
    for (uint32_t index = 0u; index < count; index++) {
        int length = snprintf(path, sizeof path, "a/p%04u/BUCK", index);
        put_row(path, (size_t)length);
    }
}

static void folders_at_the_limit_are_known_and_one_more_is_not(ctest_t *test) {
    start_limit(limit_buck);
    put_packages(LANDFIT_PACKAGES);
    CHECK_EQ_U64(test, take_back_ten("a/p0000/x.c", "a/p4095/x.c")->built_on, LANDORDER_BUILT_ON_NOTHING);
    start_limit(limit_buck);
    put_packages(LANDFIT_PACKAGES + 1u);
    CHECK_EQ_U64(test, take_back_ten("a/p0000/x.c", "a/p4095/x.c")->built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
}

static const char *long_name(uint32_t index, uint32_t length) {
    memset(limit_long_name, 'x', LIMIT_LONG);
    (void)snprintf(limit_long_name, sizeof limit_long_name, "p%04u", index);
    limit_long_name[5] = '_';
    limit_long_name[length] = '\0';
    return limit_long_name;
}

static const landorder_step *take_back_long(uint32_t last_length) {
    enum { WHOLE = LANDFIT_FOLDER_STORE / LIMIT_LONG };
    static char user[512];
    static char used_path[LIMIT_LONG + 8];
    (void)snprintf(user, sizeof user, "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                   "c_library(name = \"pkg\", srcs = [\"x.c\"], deps = [\"//%s:pkg\"])\n",
                   long_name(WHOLE, last_length));
    start_limit(user);
    (void)snprintf(used_path, sizeof used_path, "%s/x.c", long_name(WHOLE, last_length));
    for (uint32_t index = 0u; index <= WHOLE; index++) {
        int length = snprintf(limit_long_path, sizeof limit_long_path, "%s/BUCK",
                              long_name(index, index == WHOLE ? last_length : LIMIT_LONG));
        size_t start = limit_used;
        put_row(limit_long_path, (size_t)length);
        if (index == 0u) memcpy(limit_listing + start + 12u, limit_fake.buck_ids[1].hex, GITRUN_ID_BYTES);
    }
    (void)snprintf(limit_long_path, sizeof limit_long_path, "%s/x.c", long_name(0u, LIMIT_LONG));
    return take_back_ten(used_path, limit_long_path);
}

static void folder_names_at_the_limit_are_known_and_one_byte_more_is_not(ctest_t *test) {
    const landorder_step *step = take_back_long(LANDFIT_FOLDER_STORE % LIMIT_LONG);
    CHECK_EQ_U64(test, step->built_on, LANDORDER_BUILT_ON_FOLDERS_THAT_USE_THEM);
    CHECK_EQ_U64(test, step->built_on_landing, 11u);
    CHECK(test, !limit_room.buck_dirs.incomplete);
    step = take_back_long(LANDFIT_FOLDER_STORE % LIMIT_LONG + 1u);
    CHECK_EQ_U64(test, step->built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
    CHECK_EQ_U64(test, step->built_on_landing, 0u);
    CHECK(test, limit_room.buck_dirs.incomplete);
}

static size_t put_diff(uint32_t count) {
    size_t used = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        int length = snprintf(limit_diff + used, sizeof limit_diff - used, "a/p%04u/x.c", index);
        used += (size_t)length + 1u;
    }
    return used;
}

static void a_step_that_changes_more_folders_than_fit_names_the_root(ctest_t *test) {
    static const char other[] = "b/other.c";
    start_limit(limit_buck);
    put_packages(LANDFIT_PACKAGES);
    size_t used = put_diff(LANDFIT_PACKAGES);
    const landorder_step *step = fit_one(limit_diff, used)->step;
    CHECK_EQ_U64(test, step->folders, 1u);
    CHECK(test, folder_is(step, 0u, "a"));
    start_limit(limit_buck);
    put_packages(LANDFIT_PACKAGES);
    memcpy(limit_diff + used, other, sizeof other);
    step = fit_one(limit_diff, used + sizeof other)->step;
    CHECK_EQ_U64(test, step->folders, 1u);
    CHECK(test, folder_is(step, 0u, "."));
}

static void a_root_file_beside_many_deep_folders_loses_none(ctest_t *test) {
    static const char root[] = "A.txt";
    size_t used = sizeof root;
    start_limit(limit_buck);
    memcpy(limit_diff, root, used);
    for (uint32_t index = 0u; index < LANDORDER_FOLDERS + 1u; index++) {
        char path[32];
        int length = snprintf(path, sizeof path, "g%02u/deep/BUCK", index);
        put_row(path, (size_t)length);
        length = snprintf(limit_diff + used, sizeof limit_diff - used, "g%02u/deep/x.c", index);
        used += (size_t)length + 1u;
    }
    const landorder_step *step = fit_one(limit_diff, used)->step;
    CHECK_EQ_U64(test, step->folders, 1u);
    CHECK(test, folder_is(step, 0u, "."));
}

static landfit_git_status no_diff(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *paths) {
    (void)context;
    (void)from;
    (void)into;
    (void)paths;
    return LANDFIT_GIT_ERROR;
}

static void a_step_without_a_diff_names_the_root(ctest_t *test) {
    start_limit(limit_buck);
    put_packages(1u);
    limit_ops.diff_paths = no_diff;
    limit_fake.guard_answer = LANDORDER_PROTECTED_NOBODY;
    const landorder_step *step = fit_one("", 0u)->step;
    CHECK_EQ_U64(test, step->layout, LANDORDER_LAYOUT_NOT_KNOWN);
    CHECK_EQ_U64(test, step->protected, LANDORDER_PROTECTED_NOT_KNOWN);
    CHECK_EQ_U64(test, step->folders, 1u);
    CHECK(test, folder_is(step, 0u, "."));
}

static void check_written(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, limit_written, sizeof limit_written));
    CHECK_EQ_U64(test, landorder_write(&out, &limit_room.fitted), LANDORDER_FINE);
}

static const char *target_name(uint32_t index) {
    memset(limit_target, 't', MADEFILES_TARGET_MOST);
    (void)snprintf(limit_target, sizeof limit_target, "//gen%03u", index);
    limit_target[8] = ':';
    limit_target[MADEFILES_TARGET_MOST] = '\0';
    return limit_target;
}

static void put_table(void) {
    size_t used = 0u;
    for (uint32_t index = 0u; index < LANDORDER_TARGETS; index++) {
        int length = snprintf(limit_table + used, sizeof limit_table - used, "gen/d%03u/\t%s\n", index, target_name(index));
        used += (size_t)length;
    }
    size_t start = limit_used;
    put_row("madefiles.tsv", strlen("madefiles.tsv"));
    memcpy(limit_listing + start + 12u, limit_fake.made_blob_id.hex, GITRUN_ID_BYTES);
    limit_fake.made_table = limit_table;
}

static void put_longest_conflicts(void) {
    for (uint32_t index = 0u; index < LANDORDER_PATHS; index++) {
        char *path = limit_diff + (size_t)index * (MADEFILES_PATH_MOST + 1u);
        memset(path, 'x', MADEFILES_PATH_MOST);
        (void)snprintf(path, MADEFILES_PATH_MOST + 1u, "gen/d%03u/%03u", index % LANDORDER_TARGETS, index);
        path[12] = '_';
        path[MADEFILES_PATH_MOST] = '\0';
    }
    limit_fake.conflict_override = limit_diff;
    limit_fake.conflict_override_len = (size_t)LANDORDER_PATHS * (MADEFILES_PATH_MOST + 1u);
}

static void every_target_of_the_largest_table_is_named(ctest_t *test) {
    start_limit(limit_buck);
    put_table();
    put_longest_conflicts();
    const landorder_fitted *fitted = fit_one("notes.txt", sizeof "notes.txt");
    CHECK_EQ_U64(test, fitted->result, LANDORDER_FITTED_MAKE_AGAIN);
    CHECK_EQ_U64(test, fitted->paths, LANDORDER_PATHS);
    CHECK_EQ_U64(test, fitted->targets, LANDORDER_TARGETS);
    for (uint32_t index = 0u; index < LANDORDER_TARGETS; index++) {
        CHECK(test, core_str_eq(fitted->target[index].target, core_str_from_cstr(target_name(index))));
    }
    check_written(test);
}

static void a_changed_folder_with_a_tab_in_its_name_is_answered(ctest_t *test) {
    start_limit(limit_buck);
    put_row("up/BUCK", strlen("up/BUCK"));
    put_row("up/tab\tdir/BUCK", strlen("up/tab\tdir/BUCK"));
    const landorder_step *step = fit_one("up/tab\tdir/x.c", sizeof "up/tab\tdir/x.c")->step;
    CHECK_EQ_U64(test, step->folders, 1u);
    CHECK(test, folder_is(step, 0u, "up"));
    check_written(test);
}

static void a_take_back_still_tells_a_folder_with_a_tab_from_the_one_above(ctest_t *test) {
    start_limit(limit_buck);
    put_row("tab\tdir/BUCK", strlen("tab\tdir/BUCK"));
    const landorder_step *step = take_back_ten("tab\tdir/x.c", "notes.txt");
    CHECK_EQ_U64(test, step->built_on, LANDORDER_BUILT_ON_NOTHING);
    CHECK(test, folder_is(step, 0u, "."));
    check_written(test);
    start_limit(limit_buck);
    put_row("tab\tdir/BUCK", strlen("tab\tdir/BUCK"));
    CHECK_EQ_U64(test, take_back_ten("tab\tdir/x.c", "tab\tdir/y.c")->built_on, LANDORDER_BUILT_ON_SAME_FOLDERS);
}

static void the_longest_reason_is_kept_whole_and_one_byte_more_is_cut(ctest_t *test) {
    char why[LANDORDER_WHY_BYTES + 2];
    memset(why, 'w', sizeof why);
    why[LANDORDER_WHY_BYTES + 1] = '\0';
    landfit_write_refused(&limit_room, landfit_kit_digest, why);
    CHECK_EQ_U64(test, limit_room.fitted.content.fitted.why.len, LANDORDER_WHY_BYTES);
    CHECK(test, core_str_eq(limit_room.fitted.content.fitted.order, core_str_from_cstr(landfit_kit_digest)));
    check_written(test);
}

CTEST_SUITE("landfit_limits",
            {"every_target_of_the_largest_table_is_named", every_target_of_the_largest_table_is_named},
            {"a_changed_folder_with_a_tab_in_its_name_is_answered",
             a_changed_folder_with_a_tab_in_its_name_is_answered},
            {"a_take_back_still_tells_a_folder_with_a_tab_from_the_one_above",
             a_take_back_still_tells_a_folder_with_a_tab_from_the_one_above},
            {"the_longest_reason_is_kept_whole_and_one_byte_more_is_cut",
             the_longest_reason_is_kept_whole_and_one_byte_more_is_cut},
            {"a_listing_at_the_limit_is_read_and_one_byte_more_is_refused",
             a_listing_at_the_limit_is_read_and_one_byte_more_is_refused},
            {"folders_at_the_limit_are_known_and_one_more_is_not", folders_at_the_limit_are_known_and_one_more_is_not},
            {"folder_names_at_the_limit_are_known_and_one_byte_more_is_not",
             folder_names_at_the_limit_are_known_and_one_byte_more_is_not},
            {"a_step_that_changes_more_folders_than_fit_names_the_root",
             a_step_that_changes_more_folders_than_fit_names_the_root},
            {"a_root_file_beside_many_deep_folders_loses_none", a_root_file_beside_many_deep_folders_loses_none},
            {"a_step_without_a_diff_names_the_root", a_step_without_a_diff_names_the_root})
