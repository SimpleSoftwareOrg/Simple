#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/tests/boxgroupkit.h"

enum { ALL_LIMITS = BOXGROUP_MEMORY | BOXGROUP_WEIGHT | BOXGROUP_OPERATIONS | BOXGROUP_WRITTEN | BOXGROUP_PROCESSES };

typedef struct missing_case {
    const char *name;
    uint32_t bits;
} missing_case;

static const char whole[] = "memory cpu io pids";

static void expect_no_start(ctest_t *test, boxgroup *group) {
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_NOT_LIMITED);
    CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_WRONG_CALL);
    CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
    CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
}

static void t_a_missing_controller_is_not_limited(ctest_t *test) {
    static const missing_case cases[] = {
        {"cpu io pids", BOXGROUP_MEMORY},
        {"memory io pids", BOXGROUP_WEIGHT},
        {"memory cpu pids", BOXGROUP_OPERATIONS | BOXGROUP_WRITTEN},
        {"memory cpu io", BOXGROUP_PROCESSES},
        {"", ALL_LIMITS},
        {whole, 0},
    };
    for (size_t place = 0; place < sizeof cases / sizeof cases[0]; place++) {
        boxgroup *group = boxgroupkit_begin(cases[place].name, false);
        CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
        CHECK_EQ_U64(test, group->not_limited, cases[place].bits);
        CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
        CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_box);
        if (cases[place].bits != 0) {
            group = boxgroupkit_begin(cases[place].name, true);
            expect_no_start(test, group);
            CHECK_EQ_U64(test, group->not_limited, cases[place].bits);
        }
    }
}

static void t_every_file_that_is_refused_is_not_limited(ctest_t *test) {
    static const missing_case cases[] = {
        {"memory.max", BOXGROUP_MEMORY},
        {"memory.swap.max", BOXGROUP_MEMORY},
        {"memory.oom.group", BOXGROUP_MEMORY},
        {"cpu.weight", BOXGROUP_WEIGHT},
        {"io.max", BOXGROUP_OPERATIONS | BOXGROUP_WRITTEN},
        {"pids.max", BOXGROUP_PROCESSES},
    };
    static char path[128];
    for (size_t place = 0; place < sizeof cases / sizeof cases[0]; place++) {
        boxgroup *group = boxgroupkit_begin(whole, false);
        (void)snprintf(path, sizeof path, "%s/%s", boxgroupkit_box, cases[place].name);
        boxgroupkit_world()->refused_path = path;
        boxgroupkit_world()->refusal = -EINVAL;
        CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
        CHECK_EQ_U64(test, group->not_limited, cases[place].bits);
    }
}

static void t_a_text_that_is_written_in_part_is_not_limited(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit_world()->refused_path = "/groups/work/c1-e1-a7/memory.max";
    boxgroupkit_world()->refusal = 3;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_U64(test, group->not_limited, BOXGROUP_MEMORY);
}

static void expect_no_group(ctest_t *test, const char *refused_path) {
    for (uint32_t must = 0; must < 2u; must++) {
        boxgroup *group = boxgroupkit_begin(whole, must == 1u);
        boxgroupkit_world()->refused_path = refused_path;
        boxgroupkit_world()->refusal = -EACCES;
        if (must == 1u) {
            expect_no_start(test, group);
        } else {
            CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
            CHECK_EQ_I64(test, boxgroup_enter(group), BOXGROUP_OK);
            CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_parent);
            CHECK_EQ_I64(test, boxgroup_leave(group), BOXGROUP_OK);
            CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
            CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
        }
        CHECK_EQ_U64(test, group->not_limited, ALL_LIMITS);
        CHECK(test, boxgroupkit_find(boxgroupkit_box) == NULL);
    }
}

static void t_a_parent_that_is_not_handed_over_limits_nothing(ctest_t *test) {
    expect_no_group(test, "/groups/work/cgroup.controllers");
    CHECK(test, boxgroupkit_find("/groups/work/keepers") == NULL);
    expect_no_group(test, "/groups/work/keepers");
    expect_no_group(test, "/groups/work/keepers/cgroup.procs");
}

static void t_no_parent_limits_nothing(ctest_t *test) {
    for (uint32_t must = 0; must < 2u; must++) {
        boxgroup *group = boxgroupkit_begin(whole, must == 1u);
        const attemptfile_key key = {.seq = 7, .cluster = 1, .epoch = 1};
        boxgroup_config config = group->config;
        config.parent = (core_str_t){NULL, 0};
        CHECK(test, boxgroup_init(group, &config, &key));
        CHECK_EQ_I64(test, boxgroup_open(group), must == 1u ? BOXGROUP_NOT_LIMITED : BOXGROUP_OK);
        CHECK_EQ_U64(test, group->not_limited, ALL_LIMITS);
        CHECK_EQ_I64(test, boxgroup_enter(group), must == 1u ? BOXGROUP_WRONG_CALL : BOXGROUP_OK);
        CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
        CHECK_EQ_I64(test, boxgroup_close(group), BOXGROUP_OK);
        CHECK_EQ_STR(test, boxgroupkit_caller(), boxgroupkit_parent);
    }
}

static void t_must_also_asks_for_the_group_itself(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, true);
    group->config.limits = (boxgroup_limits){0};
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    group = boxgroupkit_begin(whole, true);
    group->config.limits = (boxgroup_limits){0};
    boxgroupkit_world()->refused_path = "/groups/work/keepers";
    boxgroupkit_world()->refusal = -EACCES;
    expect_no_start(test, group);
    CHECK_EQ_U64(test, group->not_limited, 0);
}

static void t_a_program_in_the_parent_itself_prevents_every_limit(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, false);
    boxgroupkit_find(boxgroupkit_parent)->programs = 1;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
    CHECK_EQ_U64(test, group->not_limited, ALL_LIMITS);
    CHECK_EQ_U64(test, group->not_handed_down, BOXGROUP_CTRL_MEMORY | BOXGROUP_CTRL_CPU | BOXGROUP_CTRL_IO | BOXGROUP_CTRL_PIDS);
}

static void t_failed_cleanup_after_not_limited_marks_left_behind(ctest_t *test) {
    boxgroup *group = boxgroupkit_begin(whole, true);
    boxgroupkit *kit = boxgroupkit_world();
    kit->refused_path = "/groups/work/c1-e1-a7/memory.max";
    kit->refusal = -EINVAL;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_NOT_LIMITED);
    CHECK(test, !group->left_behind);
    CHECK_EQ_U64(test, group->not_handed_down, 0);
    group = boxgroupkit_begin("cpu io pids", true);
    kit->refused_path = boxgroupkit_box;
    kit->refusal = -EBUSY;
    CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_NOT_LIMITED);
    CHECK(test, group->left_behind);
}

CTEST_SUITE("boxgroup_limit",
            {"a_missing_controller_is_not_limited", t_a_missing_controller_is_not_limited},
            {"every_file_that_is_refused_is_not_limited", t_every_file_that_is_refused_is_not_limited},
            {"a_text_that_is_written_in_part_is_not_limited", t_a_text_that_is_written_in_part_is_not_limited},
            {"a_parent_that_is_not_handed_over_limits_nothing", t_a_parent_that_is_not_handed_over_limits_nothing},
            {"no_parent_limits_nothing", t_no_parent_limits_nothing},
            {"must_also_asks_for_the_group_itself", t_must_also_asks_for_the_group_itself},
            {"a_program_in_the_parent_itself_prevents_every_limit", t_a_program_in_the_parent_itself_prevents_every_limit},
            {"failed_cleanup_after_not_limited_marks_left_behind", t_failed_cleanup_after_not_limited_marks_left_behind})
