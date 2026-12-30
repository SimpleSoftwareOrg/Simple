#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/tests/landfit_kit.h"

static landfit_room g_room;
static landfit_kit_fake g_fake;
static char g_listing[256];
static char g_many[LANDFIT_PATH_STORE];
static char g_write_buf[LANDORDER_STORE_BYTES];
static landfit_kit_commit g_entry;
static landfit_kit_commit g_latest;
static landfit_kit_commit g_change;
static landfit_git_ops g_wrap_ops;
static uint32_t g_join_calls;
static uint32_t g_fail_join_at;
static uint32_t g_diff_calls;
static uint32_t g_fail_diff_at;
static uint32_t g_read_calls;
static uint32_t g_fail_read_at;

static void put_commit(uint32_t number, char tag, const char *path, const char *value) {
    memset(&g_entry, 0, sizeof g_entry);
    landfit_kit_make_id(number, tag, &g_entry.commit);
    landfit_kit_make_id(number, (char)(tag + 1), &g_entry.tree);
    g_entry.present = true;
    g_entry.parent_count = 1u;
    g_entry.files[0].path = path;
    g_entry.files[0].value = value;
    g_entry.file_count = 1u;
    landfit_kit_add_commit(&g_fake, &g_entry);
}

static void check_serializable(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, g_write_buf, sizeof g_write_buf));
    CHECK_EQ_U64(test, landorder_write(&out, &g_room.fitted), LANDORDER_FINE);
}

static void a_conflict_between_two_waiting_changes_names_the_right_one(ctest_t *test) {
    static const char *const names[8] = {"f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7"};
    for (uint32_t earlier = 0u; earlier < 8u; earlier++) {
        for (uint32_t later = earlier + 1u; later < 8u; later++) {
            landfit_kit_fake_reset(&g_fake);
            put_commit(100u, 'a', "base", "zero");
            landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, later + 1u);
            for (uint32_t idx = 0u; idx <= later; idx++) {
                put_commit(idx + 1u, 'c', idx == later ? names[earlier] : names[idx], idx == later ? "clash" : "ours");
                landfit_kit_set_change(&g_room, idx, idx + 1u, &g_fake.commits[idx + 1u].commit);
            }
            landfit_options opts = {.made_table = "madefiles.tsv"};
            CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
            CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_CHANGE);
            CHECK_EQ_U64(test, g_room.fitted.content.fitted.with.change, earlier + 1u);
            check_serializable(test);
        }
    }
}

static void setup_made_listing(void) {
    int written = snprintf(g_listing, sizeof g_listing, "100644 blob %s      12\tmadefiles.tsv",
                           g_fake.made_blob_id.hex);
    g_listing[written] = '\0';
    g_fake.listing = g_listing;
    g_fake.listing_len = (size_t)written + 1u;
    g_fake.made_table = "gen/\t//gen:all\n";
}

static void made_file_then_made_dir_and_real_conflict(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_made_listing();
    put_commit(1u, 'a', "gen/out.c", "base");
    put_commit(2u, 'c', "gen/out.c", "theirs");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 10u, &g_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_MAKE_AGAIN);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.targets, 1u);
    check_serializable(test);
    opts.made_dir = "/tmp/made";
    CHECK(test, landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_FITS);
    check_serializable(test);
}

static void made_file_with_real_conflict(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_made_listing();
    memset(&g_latest, 0, sizeof g_latest);
    memset(&g_change, 0, sizeof g_change);
    landfit_kit_make_id(1u, 'a', &g_latest.commit);
    landfit_kit_make_id(1u, 'b', &g_latest.tree);
    g_latest.present = true;
    g_latest.files[0] = (landfit_kit_file){"gen/out.c", "base"};
    g_latest.files[1] = (landfit_kit_file){"src/real.c", "ours"};
    g_latest.file_count = 2u;
    landfit_kit_make_id(2u, 'c', &g_change.commit);
    landfit_kit_make_id(2u, 'd', &g_change.tree);
    g_change.present = true;
    g_change.files[0] = (landfit_kit_file){"gen/out.c", "theirs"};
    g_change.files[1] = (landfit_kit_file){"src/real.c", "theirs"};
    g_change.file_count = 2u;
    landfit_kit_add_commit(&g_fake, &g_latest);
    landfit_kit_add_commit(&g_fake, &g_change);
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 10u, &g_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv", .made_dir = "/tmp/made"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    check_serializable(test);
}

static void cut_at_512_is_real_conflict(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_made_listing();
    size_t used = 0u;
    for (uint32_t index = 0u; index < 513u; index++) {
        int piece = snprintf(g_many + used, sizeof g_many - used, "gen/file_%04u.c", index);
        used += (size_t)piece + 1u;
    }
    g_fake.conflict_override = g_many;
    g_fake.conflict_override_len = used;
    put_commit(1u, 'a', "gen/x", "a");
    put_commit(2u, 'c', "gen/x", "b");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 11u, &g_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.found, 513u);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.paths, LANDORDER_PATHS);
    check_serializable(test);
}

static void missing_commit_is_not_here(ctest_t *test) {
    static gitrun_id absent;
    landfit_kit_fake_reset(&g_fake);
    put_commit(1u, 'a', "one", "a");
    landfit_kit_make_id(99u, 'c', &absent);
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 12u, &absent);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_NOT_HERE);
    check_serializable(test);
}

static void guard_and_commits_and_limit_16(ctest_t *test) {
    static const char *const paths[LANDORDER_CHANGES] = {
        "p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8", "p9", "pa", "pb", "pc", "pd", "pe", "pf"
    };
    landfit_kit_fake_reset(&g_fake);
    g_fake.guard_answer = LANDORDER_PROTECTED_JUDGE_ALONE;
    put_commit(1u, 'a', "base", "zero");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, LANDORDER_CHANGES);
    for (uint32_t idx = 0u; idx < LANDORDER_CHANGES; idx++) {
        put_commit(idx + 2u, 'c', paths[idx], "ok");
        landfit_kit_set_change(&g_room, idx, idx + 1u, &g_fake.commits[idx + 1u].commit);
    }
    landfit_options opts = {.make_commits = true, .made_table = "madefiles.tsv"};
    CHECK(test, landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_FITS);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.steps, LANDORDER_CHANGES);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].protected, LANDORDER_PROTECTED_JUDGE_ALONE);
    CHECK(test, !core_str_eq(g_room.fitted.content.fitted.step[0].made,
                             core_str_from_cstr("0000000000000000000000000000000000000000")));
    check_serializable(test);
}

static void zero_changes_refused(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    put_commit(1u, 'a', "base", "zero");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 0u);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    check_serializable(test);
}

static void setup_three_landings(void) {
    put_commit(1u, 'a', "lib/a/x.c", "v0");
    put_commit(2u, 'a', "lib/a/x.c", "v1");
    g_fake.commits[1].parent = g_fake.commits[0].commit;
    g_fake.commits[1].message = "First\n\nLanding: 10 1/1\nLanding-change: 1.1\n"
                                "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                                "0123456789abcdef\n";
    put_commit(3u, 'a', "lib/a/y.c", "v2");
    g_fake.commits[2].parent = g_fake.commits[1].commit;
    g_fake.commits[2].message = "Second\n\nLanding: 11 1/1\nLanding-change: 2.1\n"
                                "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                                "0123456789abcdef\n";
}

static void take_back_reports_same_folder(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_three_landings();
    g_fake.commits[0].parent_count = 0u;
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    CHECK(test, landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_FITS);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_SAME_FOLDERS);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].built_on_landing, 11u);
    check_serializable(test);
}

static landfit_git_status wrap_join(void *context, const gitrun_join_order *order, gitrun_joined *joined) {
    g_join_calls += 1u;
    if (g_fail_join_at != 0u && g_join_calls == g_fail_join_at) {
        return LANDFIT_GIT_ERROR;
    }
    return landfit_kit_fake_ops()->join(context, order, joined);
}

static landfit_git_status wrap_diff(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *paths) {
    g_diff_calls += 1u;
    if (g_fail_diff_at != 0u && g_diff_calls == g_fail_diff_at) {
        return LANDFIT_GIT_ERROR;
    }
    return landfit_kit_fake_ops()->diff_paths(context, from, into, paths);
}

static landfit_git_status wrap_read_commit(void *context, const gitrun_id *commit, landfit_commit_info *info) {
    g_read_calls += 1u;
    if (g_fail_read_at != 0u && g_read_calls == g_fail_read_at) {
        return LANDFIT_GIT_ERROR;
    }
    return landfit_kit_fake_ops()->read_commit(context, commit, info);
}

static void reset_wrap_ops(void) {
    g_wrap_ops = *landfit_kit_fake_ops();
    g_wrap_ops.join = wrap_join;
    g_wrap_ops.diff_paths = wrap_diff;
    g_wrap_ops.read_commit = wrap_read_commit;
    g_join_calls = 0u;
    g_fail_join_at = 0u;
    g_diff_calls = 0u;
    g_fail_diff_at = 0u;
    g_read_calls = 0u;
    g_fail_read_at = 0u;
}

static void add_three_file_commit(uint32_t number, char tag, const char *const values[3]) {
    memset(&g_entry, 0, sizeof g_entry);
    landfit_kit_make_id(number, tag, &g_entry.commit);
    landfit_kit_make_id(number, (char)(tag + 1), &g_entry.tree);
    g_entry.present = true;
    g_entry.parent_count = 1u;
    g_entry.files[0] = (landfit_kit_file){"long_conflict_name_alpha.c", values[0]};
    g_entry.files[1] = (landfit_kit_file){"long_conflict_name_beta.c", values[1]};
    g_entry.files[2] = (landfit_kit_file){"short.c", values[2]};
    g_entry.file_count = 3u;
    landfit_kit_add_commit(&g_fake, &g_entry);
}

static void blame_preserves_conflict_paths(ctest_t *test) {
    static const char *const first_vals[3] = {"alpha1", "beta1", "latest"};
    static const char *const second_vals[3] = {"alpha2", "beta2", "theirs"};
    landfit_kit_fake_reset(&g_fake);
    put_commit(1u, 'a', "short.c", "latest");
    add_three_file_commit(2u, 'c', first_vals);
    add_three_file_commit(3u, 'c', second_vals);
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 2u);
    landfit_kit_set_change(&g_room, 0u, 1u, &g_fake.commits[1].commit);
    landfit_kit_set_change(&g_room, 1u, 2u, &g_fake.commits[2].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    const landorder_fitted *fitted = &g_room.fitted.content.fitted;
    CHECK_EQ_U64(test, fitted->result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, fitted->found, 3u);
    CHECK_EQ_U64(test, fitted->paths, 3u);
    CHECK(test, core_str_eq(fitted->path[0].path, core_str_from_cstr("long_conflict_name_alpha.c")));
    CHECK(test, core_str_eq(fitted->path[1].path, core_str_from_cstr("long_conflict_name_beta.c")));
    CHECK(test, core_str_eq(fitted->path[2].path, core_str_from_cstr("short.c")));
    check_serializable(test);
}

static void setup_undo_pair(const char *path_one, const char *path_two, const char *extra_two) {
    landfit_kit_fake_reset(&g_fake);
    put_commit(1u, 'a', path_one, "v0");
    put_commit(2u, 'a', path_one, "v1");
    g_fake.commits[1].parent = g_fake.commits[0].commit;
    g_fake.commits[1].message = "First\n\nLanding: 10 1/1\nLanding-change: 1.1\n"
                                "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                                "0123456789abcdef\n";
    memset(&g_entry, 0, sizeof g_entry);
    landfit_kit_make_id(3u, 'a', &g_entry.commit);
    landfit_kit_make_id(3u, 'b', &g_entry.tree);
    g_entry.present = true;
    g_entry.parent = g_fake.commits[1].commit;
    g_entry.parent_count = 1u;
    g_entry.files[0] = (landfit_kit_file){path_two, "v2"};
    g_entry.files[1] = (landfit_kit_file){extra_two, "v2"};
    g_entry.file_count = 2u;
    g_entry.message = "Second\n\nLanding: 11 1/1\nLanding-change: 2.1\n"
                      "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                      "0123456789abcdef\n";
    landfit_kit_add_commit(&g_fake, &g_entry);
}

static void undo_conflict_preserves_layout(ctest_t *test) {
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    setup_undo_pair("lib/mod/foo/catalog/foo.lock", "lib/mod/foo/catalog/foo.lock", "src/long_non_lock_file_name.c");
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].layout, LANDORDER_LAYOUT_YES);
    check_serializable(test);

    setup_undo_pair("src/alpha.c", "src/alpha.c", "lib/mod/foo/catalog/foo.lock");
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].layout, LANDORDER_LAYOUT_NO);
    check_serializable(test);
}

static size_t build_made_plus_overlong(void) {
    static const char first[] = "gen/out.c";
    size_t used = sizeof first;
    memcpy(g_many, first, used);
    memcpy(g_many + used, "src/", 4u);
    used += 4u;
    memset(g_many + used, 'x', LANDORDER_PATH_BYTES);
    used += LANDORDER_PATH_BYTES;
    g_many[used] = '\0';
    return used + 1u;
}

static void dropped_real_conflict_not_made_again(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_made_listing();
    g_fake.conflict_override = g_many;
    g_fake.conflict_override_len = build_made_plus_overlong();
    put_commit(1u, 'a', "gen/out.c", "a");
    put_commit(2u, 'c', "gen/out.c", "b");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 11u, &g_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.found, 2u);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.paths, 1u);
    check_serializable(test);
    opts.made_dir = "/tmp/made";
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    check_serializable(test);
}

static void made_dir_error_is_serializable_refused(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    setup_made_listing();
    g_fake.replace_ok = false;
    put_commit(1u, 'a', "gen/out.c", "base");
    put_commit(2u, 'c', "gen/out.c", "theirs");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&g_room, 0u, 10u, &g_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv", .made_dir = "/tmp/made"};
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.why, core_str_from_cstr("unsafe made file")));
    check_serializable(test);

    setup_undo_pair("gen/out.c", "gen/out.c", "other.c");
    setup_made_listing();
    g_fake.replace_ok = false;
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    opts.take_back = 10u;
    CHECK(test, !landfit_run(&g_room, &opts, landfit_kit_fake_ops(), &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.why, core_str_from_cstr("unsafe made file")));
    check_serializable(test);
}

static void blame_join_error_refuses(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    reset_wrap_ops();
    put_commit(1u, 'a', "base", "zero");
    put_commit(2u, 'c', "f0", "ours");
    put_commit(3u, 'c', "f0", "clash");
    landfit_kit_setup_order(&g_room, &g_fake.commits[0].commit, 2u);
    landfit_kit_set_change(&g_room, 0u, 1u, &g_fake.commits[1].commit);
    landfit_kit_set_change(&g_room, 1u, 2u, &g_fake.commits[2].commit);
    g_fail_join_at = 3u;
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, &g_wrap_ops, &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.why, core_str_from_cstr("blame join failed")));
    check_serializable(test);
}

static void undo_diff_error_is_not_known(ctest_t *test) {
    reset_wrap_ops();
    setup_undo_pair("lib/mod/foo/catalog/foo.lock", "lib/mod/foo/catalog/foo.lock", "other.c");
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    g_fail_diff_at = 1u;
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, &g_wrap_ops, &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_CONFLICT_WITH_LATEST);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].layout, LANDORDER_LAYOUT_NOT_KNOWN);
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.step[0].folders, 1u);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.step[0].folder[0].folder, core_str_from_cstr(".")));
    check_serializable(test);
}

static void missing_landing_names_why(ctest_t *test) {
    landfit_kit_fake_reset(&g_fake);
    reset_wrap_ops();
    setup_three_landings();
    g_fake.commits[0].parent_count = 0u;
    landfit_kit_setup_order(&g_room, &g_fake.commits[2].commit, 0u);
    landfit_options opts = {.take_back = 99u, .made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&g_room, &opts, &g_wrap_ops, &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.why, core_str_from_cstr("landing not found")));
    check_serializable(test);

    reset_wrap_ops();
    g_fail_read_at = 1u;
    CHECK(test, !landfit_run(&g_room, &opts, &g_wrap_ops, &g_fake));
    CHECK_EQ_U64(test, g_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(g_room.fitted.content.fitted.why, core_str_from_cstr("cannot read history commit")));
    check_serializable(test);
}

CTEST_SUITE("landfit_plan",
            {"a_conflict_between_two_waiting_changes_names_the_right_one",
             a_conflict_between_two_waiting_changes_names_the_right_one},
            {"made_file_then_made_dir_and_real_conflict", made_file_then_made_dir_and_real_conflict},
            {"made_file_with_real_conflict", made_file_with_real_conflict},
            {"cut_at_512_is_real_conflict", cut_at_512_is_real_conflict},
            {"missing_commit_is_not_here", missing_commit_is_not_here},
            {"guard_and_commits_and_limit_16", guard_and_commits_and_limit_16},
            {"zero_changes_refused", zero_changes_refused},
            {"take_back_reports_same_folder", take_back_reports_same_folder},
            {"blame_preserves_conflict_paths", blame_preserves_conflict_paths},
            {"undo_conflict_preserves_layout", undo_conflict_preserves_layout},
            {"dropped_real_conflict_not_made_again", dropped_real_conflict_not_made_again},
            {"made_dir_error_is_serializable_refused", made_dir_error_is_serializable_refused},
            {"blame_join_error_refuses", blame_join_error_refuses},
            {"undo_diff_error_is_not_known", undo_diff_error_is_not_known},
            {"missing_landing_names_why", missing_landing_names_why})
