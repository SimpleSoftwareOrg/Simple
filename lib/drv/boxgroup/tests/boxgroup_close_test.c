#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/tests/boxgroupkit.h"

enum { DEEPEST = 501, SIDES = 20 };

static const char whole[] = "memory cpu io pids";
static const char keepers[] = "/groups/work/keepers";

static boxgroup *running(ctest_t *test, bool kill_is_slow) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
    (void)boxgroupkit_start_program();
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_OK);
    boxgroupkit_world()->kill_is_slow = kill_is_slow;
    return group;
}

static void t_a_left_over_group_is_closed_and_not_used_again(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit_folder *box;
    uint32_t born;
    CHECK(test, boxgroupkit_add(boxgroupkit_box, 2) && boxgroupkit_add("/groups/work/c1-e1-a7/inner", 1));
    box = boxgroupkit_find(boxgroupkit_box);
    box->events = "oom_kill 1\n";
    born = box->born;
    boxgroupkit_world()->kill_is_slow = true;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_BUSY);
    CHECK_EQ_U64(test, box->killed, 2);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_WRONG_CALL);
    CHECK_EQ_U64(test, boxgroupkit_find(boxgroupkit_box)->born, born);
    boxgroupkit_programs_end();
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    box = boxgroupkit_find(boxgroupkit_box);
    CHECK(test, box != NULL && box->born > born);
    CHECK(test, boxgroupkit_find("/groups/work/c1-e1-a7/inner") == NULL);
    CHECK_EQ_STR(test, boxgroupkit_text(box, "memory.max"), "67108864");
    CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
}

static void t_closing_a_busy_group_says_so_and_works_later(ctest_t *test) {
    boxgroup *group = running(test, true);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_BUSY);
    CHECK_EQ_U64(test, boxgroupkit_find(boxgroupkit_box)->killed, 1);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_BUSY);
    boxgroupkit_programs_end();
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
    CHECK(test, boxgroupkit_find(keepers) != NULL);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
}

static void t_a_caller_that_is_still_inside_is_never_ended(ctest_t *test) {
    boxgroup *group = running(test, false);
    boxgroupkit *kit = boxgroupkit_world();
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
    kit->refused_path = "/groups/work/keepers/cgroup.procs";
    kit->refusal = -EAGAIN;
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
    CHECK_EQ_U64(test, boxgroupkit_find(boxgroupkit_box)->killed, 0);
    kit->refused_path = NULL;
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK(test, !kit->caller_was_killed);
    CHECK_EQ_STR(test, boxgroupkit_caller(), keepers);
}

static void t_a_group_that_a_dead_keeper_left_is_closed_without_opening(ctest_t *test) {
    boxgroup *group = running(test, false);
    boxgroupkit_find(boxgroupkit_box)->events = "low 0\noom_kill 1\n";
    group = boxgroupkit_again();
    CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_MEMORY);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
    CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
}

static void t_a_group_that_cannot_be_ended_is_no_busy_one(ctest_t *test) {
    boxgroup *group = running(test, false);
    boxgroupkit *kit = boxgroupkit_world();
    kit->refusal = -EACCES;
    kit->refused_path = "/groups/work/c1-e1-a7/cgroup.kill";
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
    kit->refused_path = boxgroupkit_box;
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
    kit->refused_path = "/groups/work/cgroup.controllers";
    CHECK_EQ_I64(test, boxgroup_close(boxgroupkit_again()), BOXGROUP_FAILED);
    kit->refused_path = NULL;
    kit->remove_refusal = -EACCES;
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
    kit->remove_refusal = 0;
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
}

static void t_a_try_without_a_group_has_nothing_to_close(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit *kit = boxgroupkit_world();
    CHECK(test, boxgroupkit_add(boxgroupkit_box, 1));
    boxgroupkit_find(boxgroupkit_box)->events = "oom_kill 1\n";
    kit->refused_path = "/groups/work/keepers/cgroup.procs";
    kit->refusal = -EACCES;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK_EQ_U64(test, boxgroupkit_find(boxgroupkit_box)->killed, 0);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
}

static void add_deepest(ctest_t *test) {
    static char path[BOXGROUPKIT_PATH];
    size_t used = strlen(boxgroupkit_box);
    (void)snprintf(path, sizeof path, "%s", boxgroupkit_box);
    for (uint32_t depth = 0; depth < DEEPEST; depth++) {
        (void)snprintf(path + used, sizeof path - used, "/d");
        used += 2u;
        CHECK(test, boxgroupkit_add(path, 0));
    }
    CHECK_EQ_U64(test, strlen(path), BOXGROUP_PATH_BYTES - 1);
}

static void add_sides(ctest_t *test) {
    char path[BOXGROUPKIT_WORDS];
    for (uint32_t side = 0; side < SIDES; side++) {
        (void)snprintf(path, sizeof path, "%s/side%u", boxgroupkit_box, side);
        CHECK(test, boxgroupkit_add(path, 1));
    }
}

static void t_the_deepest_group_inside_is_removed_by_one_call(ctest_t *test) {
    boxgroup *group = running(test, false);
    add_deepest(test);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK(test, boxgroupkit_find("/groups/work/c1-e1-a7/d") == NULL);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
}

static void t_a_deep_left_over_group_does_not_block_its_key(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    CHECK(test, boxgroupkit_add(boxgroupkit_box, 1));
    add_deepest(test);
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK(test, boxgroupkit_find("/groups/work/c1-e1-a7/d") == NULL);
}

static void t_many_groups_inside_take_a_second_call(ctest_t *test) {
    boxgroup *group = running(test, false);
    add_sides(test);
    add_deepest(test);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_BUSY);
    CHECK(test, boxgroupkit_find("/groups/work/c1-e1-a7/side19") == NULL);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
}

static void t_a_group_below_the_longest_path_cannot_be_removed(ctest_t *test) {
    boxgroup *group = running(test, false);
    add_deepest(test);
    boxgroupkit_world()->listed = core_str_from_cstr("d");
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) != NULL);
}

static void t_a_name_that_climbs_is_not_followed(ctest_t *test) {
    static char longest[BOXGROUP_NAME_BYTES];
    const core_str_t names[] = {{"..", 2}, {".", 1}, {"a/../..", 7}, {"a\0b", 3}, {longest, sizeof longest}};
    memset(longest, 'a', sizeof longest);
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        boxgroup *group = running(test, false);
        boxgroupkit_world()->listed = names[place];
        CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_FAILED);
        CHECK(test, boxgroupkit_find(boxgroupkit_box) != NULL && boxgroupkit_find(keepers) != NULL);
        CHECK_EQ_STR(test, group->path, boxgroupkit_box);
    }
}

CTEST_SUITE("boxgroup_close",
            {"a_left_over_group_is_closed_and_not_used_again", t_a_left_over_group_is_closed_and_not_used_again},
            {"closing_a_busy_group_says_so_and_works_later", t_closing_a_busy_group_says_so_and_works_later},
            {"a_caller_that_is_still_inside_is_never_ended", t_a_caller_that_is_still_inside_is_never_ended},
            {"a_group_that_a_dead_keeper_left_is_closed_without_opening", t_a_group_that_a_dead_keeper_left_is_closed_without_opening},
            {"a_group_that_cannot_be_ended_is_no_busy_one", t_a_group_that_cannot_be_ended_is_no_busy_one},
            {"a_try_without_a_group_has_nothing_to_close", t_a_try_without_a_group_has_nothing_to_close},
            {"the_deepest_group_inside_is_removed_by_one_call", t_the_deepest_group_inside_is_removed_by_one_call},
            {"a_deep_left_over_group_does_not_block_its_key", t_a_deep_left_over_group_does_not_block_its_key},
            {"many_groups_inside_take_a_second_call", t_many_groups_inside_take_a_second_call},
            {"a_group_below_the_longest_path_cannot_be_removed", t_a_group_below_the_longest_path_cannot_be_removed},
            {"a_name_that_climbs_is_not_followed", t_a_name_that_climbs_is_not_followed})
