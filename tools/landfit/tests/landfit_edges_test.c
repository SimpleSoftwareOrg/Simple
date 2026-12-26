#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/tests/landfit_kit.h"

static landfit_room edge_room;
static landfit_kit_fake edge_fake;
static landfit_kit_commit edge_entry;
static char edge_listing[524288];
static char edge_diff_one[131072];
static char edge_diff_two[131072];
static char edge_long_paths[LANDFIT_PATH_STORE];
static char edge_write_buf[LANDORDER_STORE_BYTES];
static const char edge_buck[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"pkg\", srcs = [\"x.c\"])\n";

static void check_edge_serializable(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, edge_write_buf, sizeof edge_write_buf));
    CHECK_EQ_U64(test, landorder_write(&out, &edge_room.fitted), LANDORDER_FINE);
}

static void put_edge_commit(uint32_t number, char tag, const char *path, const char *value) {
    memset(&edge_entry, 0, sizeof edge_entry);
    landfit_kit_make_id(number, tag, &edge_entry.commit);
    landfit_kit_make_id(number, (char)(tag + 1), &edge_entry.tree);
    edge_entry.present = true;
    edge_entry.parent_count = 1u;
    edge_entry.files[0].path = path;
    edge_entry.files[0].value = value;
    edge_entry.file_count = 1u;
    landfit_kit_add_commit(&edge_fake, &edge_entry);
}

static void setup_edge_landings(void) {
    put_edge_commit(1u, 'a', "lib/a/x.c", "v0");
    put_edge_commit(2u, 'a', "lib/a/x.c", "v1");
    edge_fake.commits[1].parent = edge_fake.commits[0].commit;
    edge_fake.commits[1].message = "First\n\nLanding: 10 1/1\nLanding-change: 1.1\n"
                                   "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                                   "0123456789abcdef\n";
    put_edge_commit(3u, 'a', "lib/a/y.c", "v2");
    edge_fake.commits[2].parent = edge_fake.commits[1].commit;
    edge_fake.commits[2].message = "Second\n\nLanding: 11 1/1\nLanding-change: 2.1\n"
                                   "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef"
                                   "0123456789abcdef\n";
    edge_fake.commits[0].parent_count = 0u;
}

static void build_edge_listing(uint32_t count, bool four_digits) {
    landfit_kit_add_buck(&edge_fake, 1u, edge_buck);
    size_t used = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        int head = snprintf(edge_listing + used, sizeof edge_listing - used,
                            "100644 blob %s %7zu\t", edge_fake.buck_ids[0].hex, strlen(edge_buck));
        used += (size_t)head;
        int tail = four_digits ? snprintf(edge_listing + used, sizeof edge_listing - used, "p%04u/BUCK", index)
                                : snprintf(edge_listing + used, sizeof edge_listing - used, "p%02u/BUCK", index);
        used += (size_t)tail + 1u;
    }
    edge_fake.listing = edge_listing;
    edge_fake.listing_len = used;
}

static size_t build_edge_diff(char *buffer, size_t cap, uint32_t count, uint32_t variant) {
    size_t used = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        int wrote = 0;
        if (variant == 0u) wrote = snprintf(buffer + used, cap - used, "p%02u/x.c", index);
        else if (variant == 1u) wrote = snprintf(buffer + used, cap - used, "p%04u/x.c", index);
        else wrote = snprintf(buffer + used, cap - used, "p%04u/x2.c", index);
        used += (size_t)wrote + 1u;
    }
    return used;
}

static size_t build_edge_diff_with_root(char *buffer, size_t cap, uint32_t count, uint32_t variant) {
    static const char root_file[] = "a_root.txt";
    memcpy(buffer, root_file, sizeof root_file);
    return sizeof root_file + build_edge_diff(buffer + sizeof root_file, cap - sizeof root_file, count, variant);
}

static void take_back_over_32_folders_keeps_exact_built_on(ctest_t *test) {
    landfit_kit_fake_reset(&edge_fake);
    setup_edge_landings();
    build_edge_listing(33u, false);
    edge_fake.commits[1].diff_override = edge_diff_one;
    edge_fake.commits[1].diff_override_len = build_edge_diff(edge_diff_one, sizeof edge_diff_one, 33u, 0u);
    edge_fake.commits[2].diff_override = "notes.txt";
    edge_fake.commits[2].diff_override_len = sizeof "notes.txt";
    landfit_kit_setup_order(&edge_room, &edge_fake.commits[2].commit, 0u);
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    CHECK(test, landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_NOTHING);
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on_landing, 0u);
    check_edge_serializable(test);

    edge_fake.commits[2].diff_override = "p00/x2.c";
    edge_fake.commits[2].diff_override_len = sizeof "p00/x2.c";
    CHECK(test, landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_SAME_FOLDERS);
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on_landing, 11u);
    check_edge_serializable(test);
}

static void take_back_folder_overflow_is_not_known(ctest_t *test) {
    landfit_kit_fake_reset(&edge_fake);
    setup_edge_landings();
    build_edge_listing(LANDFIT_PACKAGES, true);
    edge_fake.commits[1].diff_override = edge_diff_one;
    edge_fake.commits[1].diff_override_len =
        build_edge_diff_with_root(edge_diff_one, sizeof edge_diff_one, LANDFIT_PACKAGES, 1u);
    edge_fake.commits[2].diff_override = "p4095/x2.c";
    edge_fake.commits[2].diff_override_len = sizeof "p4095/x2.c";
    landfit_kit_setup_order(&edge_room, &edge_fake.commits[2].commit, 0u);
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    CHECK(test, landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].folders, 1u);
    CHECK(test, core_str_eq(edge_room.fitted.content.fitted.step[0].folder[0].folder, core_str_from_cstr(".")));
    check_edge_serializable(test);

    edge_fake.commits[1].diff_override = "p4095/x.c";
    edge_fake.commits[1].diff_override_len = sizeof "p4095/x.c";
    edge_fake.commits[2].diff_override = edge_diff_two;
    edge_fake.commits[2].diff_override_len =
        build_edge_diff_with_root(edge_diff_two, sizeof edge_diff_two, LANDFIT_PACKAGES, 2u);
    CHECK(test, landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
    check_edge_serializable(test);
}

static void trim_fitted_paths_sets_why(ctest_t *test) {
    landfit_kit_fake_reset(&edge_fake);
    size_t used = 0u;
    for (uint32_t index = 0u; index < 100u; index++) {
        int head = snprintf(edge_long_paths + used, sizeof edge_long_paths - used, "p%03u_", index);
        used += (size_t)head;
        memset(edge_long_paths + used, 'x', 2613u);
        used += 2613u;
        edge_long_paths[used] = '\0';
        used += 1u;
    }
    edge_fake.conflict_override = edge_long_paths;
    edge_fake.conflict_override_len = used;
    put_edge_commit(1u, 'a', "base", "a");
    put_edge_commit(2u, 'c', "base", "b");
    landfit_kit_setup_order(&edge_room, &edge_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&edge_room, 0u, 11u, &edge_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.found, 100u);
    CHECK(test, edge_room.fitted.content.fitted.paths < 100u);
    CHECK(test, edge_room.fitted.content.fitted.why.len > 0u);
    check_edge_serializable(test);
}

static void symlink_madefiles_is_refused(ctest_t *test) {
    landfit_kit_fake_reset(&edge_fake);
    int written = snprintf(edge_listing, sizeof edge_listing, "120000 blob %s      12\tmadefiles.tsv",
                           edge_fake.made_blob_id.hex);
    edge_fake.listing = edge_listing;
    edge_fake.listing_len = (size_t)written + 1u;
    edge_fake.made_table = "gen/\t//gen:all\n";
    put_edge_commit(1u, 'a', "gen/out.c", "base");
    put_edge_commit(2u, 'c', "gen/out.c", "theirs");
    landfit_kit_setup_order(&edge_room, &edge_fake.commits[0].commit, 1u);
    landfit_kit_set_change(&edge_room, 0u, 10u, &edge_fake.commits[1].commit);
    landfit_options opts = {.made_table = "madefiles.tsv"};
    CHECK(test, !landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.result, LANDORDER_FITTED_REFUSED);
    CHECK(test, core_str_eq(edge_room.fitted.content.fitted.why, core_str_from_cstr("invalid madefiles table")));
    check_edge_serializable(test);
}

static void symlink_buck_is_not_known(ctest_t *test) {
    landfit_kit_fake_reset(&edge_fake);
    setup_edge_landings();
    landfit_kit_add_buck(&edge_fake, 1u, edge_buck);
    int written = snprintf(edge_listing, sizeof edge_listing, "120000 blob %s      12\tlib/base/BUCK",
                           edge_fake.buck_ids[0].hex);
    edge_fake.listing = edge_listing;
    edge_fake.listing_len = (size_t)written + 1u;
    landfit_kit_setup_order(&edge_room, &edge_fake.commits[2].commit, 0u);
    landfit_options opts = {.take_back = 10u, .made_table = "madefiles.tsv"};
    CHECK(test, landfit_run(&edge_room, &opts, landfit_kit_fake_ops(), &edge_fake));
    CHECK_EQ_U64(test, edge_room.fitted.content.fitted.step[0].built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
    check_edge_serializable(test);
}

CTEST_SUITE("landfit_edges",
            {"take_back_over_32_folders_keeps_exact_built_on", take_back_over_32_folders_keeps_exact_built_on},
            {"take_back_folder_overflow_is_not_known", take_back_folder_overflow_is_not_known},
            {"trim_fitted_paths_sets_why", trim_fitted_paths_sets_why},
            {"symlink_madefiles_is_refused", symlink_madefiles_is_refused},
            {"symlink_buck_is_not_known", symlink_buck_is_not_known})
