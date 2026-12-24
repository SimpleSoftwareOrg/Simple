#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/tests/boxgroupkit.h"

static const char whole[] = "memory cpu io pids";

static void t_the_limits_of_a_try_are_written_before_its_program_starts(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, true);
    const boxgroupkit_folder *then;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
    then = boxgroupkit_start_program();
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_OK);
    CHECK_EQ_STR(test, then->path, boxgroupkit_box);
    CHECK_EQ_STR(test, boxgroupkit_text(then, "memory.max"), "67108864");
    CHECK_EQ_STR(test, boxgroupkit_text(then, "memory.swap.max"), "0");
    CHECK_EQ_STR(test, boxgroupkit_text(then, "memory.oom.group"), "1");
    CHECK_EQ_STR(test, boxgroupkit_text(then, "cpu.weight"), "25");
    CHECK_EQ_STR(test, boxgroupkit_text(then, "io.max"), "259:3 riops=300 wiops=300;259:3 wbps=5000000");
    CHECK_EQ_STR(test, boxgroupkit_text(then, "pids.max"), "40");
    CHECK_EQ_U64(test, group->not_limited, 0);
}

static void t_the_caller_is_in_the_group_only_for_the_start(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_parent);
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_STR(test, boxgroupkit_caller(), "/groups/work/keepers");
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
    CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_box);
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_OK);
    CHECK_EQ_STR(test, boxgroupkit_caller(), "/groups/work/keepers");
}

static void t_a_limit_that_is_not_named_is_not_written(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin("pids", true);
    const boxgroupkit_folder *box;
    group->config.limits = (boxgroup_limits){.processes = 9};
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_U64(test, group->not_limited, 0);
    box = boxgroupkit_find(boxgroupkit_box);
    CHECK(test, box != NULL);
    CHECK_EQ_STR(test, boxgroupkit_text(box, "pids.max"), "9");
    CHECK_EQ_STR(test, box->files[1].name, "");
}

static void t_a_step_that_fails_is_said(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit *kit = boxgroupkit_world();
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    kit->refusal = -EAGAIN;
    kit->refused_path = "/groups/work/c1-e1-a7/cgroup.procs";
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_FAILED);
    kit->refused_path = "/groups/work/keepers/cgroup.procs";
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_FAILED);
    kit->refused_path = NULL;
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_OK);
}

static void t_a_group_that_cannot_be_made_starts_nothing(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit *kit = boxgroupkit_world();
    kit->refusal = -EAGAIN;
    kit->refused_path = boxgroupkit_box;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_FAILED);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_WRONG_CALL);
    kit->refused_path = NULL;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
}

static void t_calls_out_of_order_are_refused(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_WRONG_CALL);
    CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_WRONG_CALL);
    CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_parent);
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_WRONG_CALL);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_WRONG_CALL);
}

static void t_a_wrong_config_is_refused(ctest_t *test) {
    static char longest[BOXGROUP_PATH_BYTES];
    const attemptfile_key key = {.seq = 7, .cluster = 1, .epoch = 1};
    const attemptfile_key no_key = {.seq = 0, .cluster = 1, .epoch = 1};
    static boxgroup group;
    boxgroup_sys part = boxgroupkit_sys;
    boxgroup_config config = {&boxgroupkit_sys, NULL, core_str_from_cstr("/groups"), {0}, false};
    CHECK(test, boxgroup_init(&group, &config, &key));
    CHECK_EQ_STR(test, group.folder, "/groups/c1-e1-a7");
    CHECK(test, !boxgroup_init(&group, &config, &no_key));
    config.parent = core_str_from_cstr("groups");
    CHECK(test, !boxgroup_init(&group, &config, &key));
    memset(longest, 'a', sizeof longest);
    longest[0] = '/';
    config.parent = (core_str_t){longest, BOXGROUP_PATH_BYTES - 41};
    CHECK(test, boxgroup_init(&group, &config, &key));
    config.parent.len++;
    CHECK(test, !boxgroup_init(&group, &config, &key));
    config.parent = core_str_from_cstr("/groups");
    part.list = NULL;
    config.sys = &part;
    CHECK(test, !boxgroup_init(&group, &config, &key));
}

CTEST_SUITE("boxgroup_open",
            {"the_limits_of_a_try_are_written_before_its_program_starts", t_the_limits_of_a_try_are_written_before_its_program_starts},
            {"the_caller_is_in_the_group_only_for_the_start", t_the_caller_is_in_the_group_only_for_the_start},
            {"a_limit_that_is_not_named_is_not_written", t_a_limit_that_is_not_named_is_not_written},
            {"a_step_that_fails_is_said", t_a_step_that_fails_is_said},
            {"a_group_that_cannot_be_made_starts_nothing", t_a_group_that_cannot_be_made_starts_nothing},
            {"calls_out_of_order_are_refused", t_calls_out_of_order_are_refused},
            {"a_wrong_config_is_refused", t_a_wrong_config_is_refused})
