#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/briefform/tests/briefform_kit.h"

static briefform_parts parts;
static char room[BRIEFFORM_ROOM];
static char again[BRIEFFORM_ROOM];

static void t_a_whole_brief_for_each_job(ctest_t *test) {
    static const uint32_t bytes[] = {1373, 1748, 1402, 1971, 1464, 1435, 1096, 1090, 1172};
    static const uint32_t same[] = {367, 373, 370, 371, 399, 384, 363, 343, 383};
    for (uint32_t place = 0; place < CREWROLE_JOBS; place++) {
        crewrole_job job = (crewrole_job)(place + 1u);
        briefform_kit_sample(&parts, job);
        briefform_brief brief = briefform_write(&parts, room);
        CHECK_EQ_U64(test, brief.reason, BRIEFFORM_OK);
        CHECK_EQ_U64(test, brief.left_out, 0);
        CHECK_EQ_U64(test, brief.text.len, bytes[place]);
        CHECK_EQ_U64(test, brief.same_bytes, same[place]);
        CHECK(test, core_str_eq(brief.text, briefform_kit_kept(job)));
    }
}

static void t_the_same_parts_give_the_same_bytes(ctest_t *test) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    memset(again, 'x', sizeof again);
    briefform_brief first = briefform_write(&parts, room);
    briefform_brief second = briefform_write(&parts, again);
    CHECK(test, first.text.len > 0 && core_str_eq(first.text, second.text));
}

static void t_two_tasks_share_the_same_beginning(ctest_t *test) {
    static const briefform_text goal = {{"Coats are found again.", 22}, false};
    static const core_str_t folder = {"systems/coats", 13};
    static const briefform_rule rule = {{"A coat has one number.", 22}, 3};
    briefform_kit_sample(&parts, CREWROLE_CODER);
    briefform_brief first = briefform_write(&parts, room);
    parts.goals = &goal;
    parts.goal_count = 1;
    parts.task = briefform_kit_outside("Give each coat a number.");
    parts.folders = &folder;
    parts.folder_count = 1;
    parts.map = briefform_kit_own("lib/ds/other: Something else\n");
    parts.design.rules = &rule;
    parts.design.rule_count = 1;
    briefform_brief second = briefform_write(&parts, again);
    CHECK_EQ_U64(test, first.same_bytes, 371);
    CHECK_EQ_U64(test, second.same_bytes, 371);
    CHECK(test, memcmp(room, again, 371) == 0);
    CHECK(test, memcmp(room + 371, "\n# Goal\n", 8) == 0 && memcmp(again + 371, "\n# Goal\n", 8) == 0);
    CHECK(test, !core_str_eq(first.text, second.text));
}

CTEST_SUITE("briefform_kept",
            {"a_whole_brief_for_each_job", t_a_whole_brief_for_each_job},
            {"the_same_parts_give_the_same_bytes", t_the_same_parts_give_the_same_bytes},
            {"two_tasks_share_the_same_beginning", t_two_tasks_share_the_same_beginning})
