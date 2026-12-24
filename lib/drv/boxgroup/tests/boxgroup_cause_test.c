#include <errno.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/tests/boxgroupkit.h"

typedef struct cause_case {
    const char *events;
    attemptfile_cause cause;
} cause_case;

static void t_the_cause_is_memory_only_when_the_kernel_ended_something(ctest_t *test) {
    static const cause_case cases[] = {
        {"low 0\nhigh 0\nmax 12\noom 1\noom_kill 1\noom_group_kill 1\n", ATTEMPTFILE_CAUSE_MEMORY},
        {"low 0\nhigh 0\nmax 12\noom 1\noom_kill 0\noom_group_kill 0\n", ATTEMPTFILE_CAUSE_NONE},
        {"oom_kill 38", ATTEMPTFILE_CAUSE_MEMORY},
        {"oom_group_kill 1\n", ATTEMPTFILE_CAUSE_NONE},
        {"local_oom_kill 1\n", ATTEMPTFILE_CAUSE_NONE},
        {"oom_kill \n", ATTEMPTFILE_CAUSE_NONE},
        {"oom_kill x\n", ATTEMPTFILE_CAUSE_NONE},
        {"\n\noom_kill 2\n", ATTEMPTFILE_CAUSE_MEMORY},
        {"", ATTEMPTFILE_CAUSE_NONE},
    };
    for (size_t place = 0; place < sizeof cases / sizeof cases[0]; place++) {
        boxgroup *group = boxgroupkit_begin("memory", false);
        CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
        CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
        boxgroupkit_find(boxgroupkit_box)->events = cases[place].events;
        CHECK_EQ_I64(test, boxgroup_cause(group), cases[place].cause);
    }
}

static void t_a_file_that_cannot_be_read_is_no_cause(ctest_t *test) {
    static const int64_t answers[] = {-EACCES, BOXGROUP_TEXT_BYTES + 1};
    for (size_t place = 0; place < sizeof answers / sizeof answers[0]; place++) {
        boxgroup *group = boxgroupkit_begin("memory", false);
        CHECK_EQ_I64(test, boxgroup_open(group), BOXGROUP_OK);
        boxgroupkit_find(boxgroupkit_box)->events = "oom_kill 1\n";
        CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_MEMORY);
        boxgroupkit_world()->refused_path = "/groups/work/c1-e1-a7/memory.events";
        boxgroupkit_world()->refusal = answers[place];
        CHECK_EQ_I64(test, boxgroup_cause(group), ATTEMPTFILE_CAUSE_NONE);
    }
}

CTEST_SUITE("boxgroup_cause",
            {"the_cause_is_memory_only_when_the_kernel_ended_something", t_the_cause_is_memory_only_when_the_kernel_ended_something},
            {"a_file_that_cannot_be_read_is_no_cause", t_a_file_that_cannot_be_read_is_no_cause})
