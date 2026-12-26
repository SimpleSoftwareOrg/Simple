#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/gitrun/tests/gitrun_kit.h"

static gitrun_kit refuse_kit;
static gitrun refuse_git;
static char long_buffer[GITRUN_MESSAGE_BYTES + 4];
static char person_buffer[GITRUN_PERSON_BYTES + 4];
static char name_buffer[GITRUN_NAME_BYTES + 4];
static char refuse_path_a[GITRUN_KIT_PATH];
static char refuse_path_b[GITRUN_KIT_PATH];

static bool ran_exists(void) {
    return gitrun_kit_path_of(&refuse_kit, "ran", refuse_path_a, sizeof refuse_path_a) && gitrun_kit_exists(refuse_path_a);
}

static void check_bad_id_asks(ctest_t *test, const gitrun_id *bad_id) {
    gitrun_id out_id;
    bool before = true;
    gitrun_joined joined;
    memset(&out_id, 'x', sizeof out_id);
    CHECK_EQ_I64(test, gitrun_tree_of(&refuse_git, bad_id, &out_id), GITRUN_REFUSED);
    CHECK(test, gitrun_kit_id_zero(&out_id) && gitrun_code(&refuse_git) == 0);
    CHECK_EQ_I64(test, gitrun_is_before(&refuse_git, bad_id, &refuse_kit.first, &before), GITRUN_REFUSED);
    CHECK(test, !before);
    CHECK_EQ_I64(test, gitrun_is_before(&refuse_git, &refuse_kit.first, bad_id, &before), GITRUN_REFUSED);
    gitrun_join_order join_a = {.ours = bad_id, .theirs = &refuse_kit.first, .ancestor = NULL};
    gitrun_join_order join_b = {.ours = &refuse_kit.first, .theirs = bad_id, .ancestor = NULL};
    gitrun_join_order join_c = {.ours = &refuse_kit.first, .theirs = &refuse_kit.second, .ancestor = bad_id};
    memset(&joined, 'x', sizeof joined);
    CHECK_EQ_I64(test, gitrun_join(&refuse_git, &join_a, &joined), GITRUN_REFUSED);
    CHECK(test, gitrun_kit_joined_zero(&joined));
    CHECK_EQ_I64(test, gitrun_join(&refuse_git, &join_b, &joined), GITRUN_REFUSED);
    CHECK_EQ_I64(test, gitrun_join(&refuse_git, &join_c, &joined), GITRUN_REFUSED);
}

static void check_bad_id_makes(ctest_t *test, const gitrun_id *bad_id, bool skip_move_from) {
    gitrun_id out_id;
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, bad_id, refuse_kit.work), GITRUN_REFUSED);
    gitrun_commit_order com_a = {
        .tree = bad_id, .parent = &refuse_kit.first,
        .person = core_str_from_cstr("Ann"), .address = core_str_from_cstr("a@b"),
        .seconds = 1u, .message = core_str_from_cstr("m"),
    };
    gitrun_commit_order com_b = com_a;
    com_b.tree = &refuse_kit.first;
    com_b.parent = bad_id;
    CHECK_EQ_I64(test, gitrun_commit(&refuse_git, &com_a, &out_id), GITRUN_REFUSED);
    CHECK_EQ_I64(test, gitrun_commit(&refuse_git, &com_b, &out_id), GITRUN_REFUSED);
    gitrun_move_order mov_a = {.name = core_str_from_cstr("refs/heads/a"), .from = bad_id, .into = &refuse_kit.first};
    gitrun_move_order mov_b = {.name = core_str_from_cstr("refs/heads/a"), .from = &refuse_kit.first, .into = bad_id};
    if (!skip_move_from) {
        CHECK_EQ_I64(test, gitrun_move(&refuse_git, &mov_a), GITRUN_REFUSED);
    }
    CHECK_EQ_I64(test, gitrun_move(&refuse_git, &mov_b), GITRUN_REFUSED);
}

static void check_bad_id_everywhere(ctest_t *test, const gitrun_id *bad_id, bool skip_move_from) {
    check_bad_id_asks(test, bad_id);
    check_bad_id_makes(test, bad_id, skip_move_from);
}

static void t_a_name_that_looks_like_an_option_is_refused(ctest_t *test) {
    static const char *const options[] = {"-x", "--all"};
    gitrun_id out_id;
    gitrun_id dash_id = {.hex = "-"};
    gitrun_id short_id;
    memset(&short_id, 0, sizeof short_id);
    memset(short_id.hex, 'a', GITRUN_ID_BYTES - 1u);
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo ran >> \"$GIT_DIR/ran\"; echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    for (size_t index = 0u; index < sizeof options / sizeof options[0]; index++) {
        core_str_t name = core_str_from_cstr(options[index]);
        gitrun_move_order order = {.name = name, .from = &refuse_kit.first, .into = &refuse_kit.second};
        CHECK_EQ_I64(test, gitrun_id_of(&refuse_git, name, &out_id), GITRUN_REFUSED);
        CHECK_EQ_I64(test, gitrun_move(&refuse_git, &order), GITRUN_REFUSED);
    }
    check_bad_id_everywhere(test, &dash_id, false);
    check_bad_id_everywhere(test, &short_id, false);
    CHECK(test, !ran_exists());
}

static void t_each_wrong_name_is_refused(ctest_t *test) {
    static const char *const bad_names[] = {
        "HEAD", "heads/main", "-abcde", "refs/", "refs/a..b", "refs//a", "refs/.a", "refs/a/",
        "refs/a.", "refs/a.lock", "refs/a b", "refs/a^", "refs/a@{1}",
    };
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo ran >> \"$GIT_DIR/ran\"; echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    for (size_t index = 0u; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        CHECK_EQ_I64(test, gitrun_id_of(&refuse_git, core_str_from_cstr(bad_names[index]), &out_id), GITRUN_REFUSED);
    }
    memcpy(name_buffer, "refs/", 5u);
    memset(name_buffer + 5u, 'a', GITRUN_NAME_BYTES - 4u);
    CHECK_EQ_I64(test, gitrun_id_of(&refuse_git, (core_str_t){name_buffer, GITRUN_NAME_BYTES + 1u}, &out_id), GITRUN_REFUSED);
    CHECK(test, !ran_exists());
    CHECK_EQ_I64(test, gitrun_id_of(&refuse_git, core_str_from_cstr("refs/a"), &out_id), GITRUN_OK);
    CHECK_EQ_I64(test, gitrun_id_of(&refuse_git, (core_str_t){name_buffer, GITRUN_NAME_BYTES}, &out_id), GITRUN_OK);
}

static void t_zeros_only_as_the_old_id(ctest_t *test) {
    gitrun_move_order order = {
        .name = core_str_from_cstr("refs/heads/a"),
        .from = &refuse_kit.zero,
        .into = &refuse_kit.first,
    };
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo ran >> \"$GIT_DIR/ran\""));
    check_bad_id_everywhere(test, &refuse_kit.zero, true);
    CHECK(test, !ran_exists());
    CHECK_EQ_I64(test, gitrun_move(&refuse_git, &order), GITRUN_OK);
    CHECK(test, ran_exists());
}

static void check_bad_commit(ctest_t *test, const gitrun_commit_order *order) {
    gitrun_id out_id;
    CHECK_EQ_I64(test, gitrun_commit(&refuse_git, order, &out_id), GITRUN_REFUSED);
    CHECK(test, gitrun_kit_id_zero(&out_id));
}

static void check_bad_people(ctest_t *test, const gitrun_commit_order *base) {
    static const char *const bad_names[] = {"", "a<b", "a\nb"};
    gitrun_commit_order order;
    for (size_t index = 0u; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        order = *base;
        order.person = core_str_from_cstr(bad_names[index]);
        check_bad_commit(test, &order);
    }
    order = *base;
    order.person = (core_str_t){person_buffer, GITRUN_PERSON_BYTES + 1u};
    check_bad_commit(test, &order);
    order = *base;
    order.address = core_str_from_cstr("a>b");
    check_bad_commit(test, &order);
}

static void check_bad_times_and_messages(ctest_t *test, const gitrun_commit_order *base) {
    gitrun_commit_order order = *base;
    order.seconds = 253402300800ULL;
    check_bad_commit(test, &order);
    order = *base;
    order.message = core_str_from_cstr("");
    check_bad_commit(test, &order);
    order = *base;
    order.message = (core_str_t){long_buffer, GITRUN_MESSAGE_BYTES + 1u};
    check_bad_commit(test, &order);
    order = *base;
    order.message = (core_str_t){"a\0b", 3u};
    check_bad_commit(test, &order);
}

static void t_each_wrong_figure_is_refused(ctest_t *test) {
    gitrun_id out_id;
    memset(person_buffer, 'a', sizeof person_buffer);
    memset(long_buffer, 'm', sizeof long_buffer);
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo ran >> \"$GIT_DIR/ran\"; echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    gitrun_commit_order base = {
        .tree = &refuse_kit.first, .parent = &refuse_kit.second,
        .person = core_str_from_cstr("Ann"), .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 1u, .message = core_str_from_cstr("hi"),
    };
    check_bad_people(test, &base);
    check_bad_times_and_messages(test, &base);
    CHECK(test, !ran_exists());
    base.person = (core_str_t){person_buffer, GITRUN_PERSON_BYTES};
    base.address = (core_str_t){person_buffer, GITRUN_PERSON_BYTES};
    base.seconds = 253402300799ULL;
    CHECK_EQ_I64(test, gitrun_commit(&refuse_git, &base, &out_id), GITRUN_OK);
}

static bool make_dir_with_file(const char *name, const char *suffix) {
    if (!gitrun_kit_folder(&refuse_kit, name, refuse_path_a, sizeof refuse_path_a)) {
        return false;
    }
    if (snprintf(refuse_path_b, sizeof refuse_path_b, "%s%s", refuse_path_a, suffix) <= 0) {
        return false;
    }
    return gitrun_kit_write_file(refuse_path_b, "x", 1u);
}

static void t_a_folder_must_be_empty(ctest_t *test) {
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo ran >> \"$GIT_DIR/ran\""));
    CHECK(test, make_dir_with_file("used", "/file"));
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, refuse_path_a), GITRUN_REFUSED);
    CHECK(test, snprintf(refuse_path_a, sizeof refuse_path_a, "%s/none", refuse_kit.base) > 0);
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, refuse_path_a), GITRUN_REFUSED);
    CHECK(test, make_dir_with_file("indexed", ".index"));
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, refuse_path_a), GITRUN_REFUSED);
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, "relative/folder"), GITRUN_REFUSED);
    CHECK(test, !ran_exists());
}

static void t_the_index_goes_away(ctest_t *test) {
    CHECK(test, gitrun_kit_setup(&refuse_kit, &refuse_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, snprintf(refuse_path_b, sizeof refuse_path_b, "%s.index", refuse_kit.work) > 0);
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo x > \"$GIT_INDEX_FILE\"; exit 0"));
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, refuse_kit.work), GITRUN_OK);
    CHECK(test, !gitrun_kit_exists(refuse_path_b));
    CHECK(test, gitrun_kit_script(&refuse_kit, "echo x > \"$GIT_INDEX_FILE\"; exit 1"));
    CHECK_EQ_I64(test, gitrun_lay(&refuse_git, &refuse_kit.first, refuse_kit.work), GITRUN_SAID_NO);
    CHECK(test, !gitrun_kit_exists(refuse_path_b));
}

CTEST_SUITE("gitrun_refuse",
    {"a_name_that_looks_like_an_option_is_refused", t_a_name_that_looks_like_an_option_is_refused},
    {"each_wrong_name_is_refused", t_each_wrong_name_is_refused},
    {"zeros_only_as_the_old_id", t_zeros_only_as_the_old_id},
    {"each_wrong_figure_is_refused", t_each_wrong_figure_is_refused},
    {"a_folder_must_be_empty", t_a_folder_must_be_empty},
    {"the_index_goes_away", t_the_index_goes_away})
