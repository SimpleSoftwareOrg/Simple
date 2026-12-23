#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"

static void t_a_step_id_carries_the_run_and_the_step(ctest_t *test) {
    uint64_t first = brief_step_id(1000u, BRIEF_STEP_ISSUE);
    uint64_t last = brief_step_id(1000u, BRIEF_STEP_PUT);
    CHECK_EQ_U64(test, first, 5260204364768740328u);
    CHECK_EQ_U64(test, brief_step_id(1000u, BRIEF_STEP_HEAD), 5332261958806668264u);
    CHECK_EQ_U64(test, brief_step_id(1000u, BRIEF_STEP_RULES), 5404319552844596200u);
    CHECK_EQ_U64(test, brief_step_id(1000u, BRIEF_STEP_STORE), 5476377146882524136u);
    CHECK_EQ_U64(test, last, 5548434740920452072u);
    CHECK_EQ_U64(test, brief_step_id(1000u, BRIEF_STEP_SCAN), 5620492334958380008u);
    CHECK(test, brief_is_step(first));
    CHECK_EQ_U64(test, brief_step_of(first), BRIEF_STEP_ISSUE);
    CHECK_EQ_U64(test, brief_step_of(last), BRIEF_STEP_PUT);
    CHECK_EQ_U64(test, brief_target_of(last), 1000u);
    CHECK_EQ_U64(test, brief_step_id(0u, BRIEF_STEP_ISSUE), 0u);
    CHECK_EQ_U64(test, brief_step_id(1000u, BRIEF_STEPS), 0u);
    CHECK_EQ_U64(test, brief_step_id(72057594037927936u, BRIEF_STEP_ISSUE), 0u);
    CHECK(test, brief_run_id_ok(72057594037927935u));
    CHECK(test, !brief_run_id_ok(72057594037927936u));
}

static void t_only_the_store_has_no_program(ctest_t *test) {
    for (uint8_t step = 0; step < BRIEF_STEPS; step++) {
        CHECK(test, (brief_program_name(step)[0] == 0) == (step == BRIEF_STEP_STORE));
    }
    CHECK_EQ_STR(test, brief_program_name(BRIEF_STEP_SCAN), brief_scan_program);
    CHECK_EQ_STR(test, brief_program_name(BRIEF_STEP_PUT), "install-brief");
    CHECK_EQ_STR(test, brief_program_name(BRIEF_STEPS), "");
}

static void t_other_ids_are_not_brief_steps(ctest_t *test) {
    CHECK(test, !brief_is_step(1000u));
    CHECK(test, !brief_is_step(4683743612465316840u));
    CHECK(test, !brief_is_step(((uint64_t)1 << 62) | ((uint64_t)15 << 56) | 1000u));
    CHECK(test, !brief_is_step(((uint64_t)1 << 62) | ((uint64_t)9 << 56)));
    CHECK(test, !brief_is_step(((uint64_t)1 << 63) | 1000u));
    CHECK_EQ_U64(test, brief_step_of(1000u), BRIEF_STEPS);
    CHECK_EQ_U64(test, brief_target_of(1000u), 0u);
}

static void t_the_programs_places_and_hex(ctest_t *test) {
    char hex[BRIEF_HASH_HEX];
    uint8_t hash[BRIEF_HASH_BYTES];
    memset(hash, 0xab, sizeof hash);
    hash[0] = 0x01u;
    hash[BRIEF_HASH_BYTES - 1] = 0xf0u;
    brief_hex(hash, hex);
    CHECK_EQ_MEM(test, hex, 4u, "01ab", 4u);
    CHECK_EQ_MEM(test, hex + 60, 4u, "abf0", 4u);
    CHECK_EQ_STR(test, brief_programs[BRIEF_PROGRAM_ISSUE], "gh-issue");
    CHECK_EQ_STR(test, brief_programs[BRIEF_PROGRAM_HEAD], "git-head");
    CHECK_EQ_STR(test, brief_programs[BRIEF_PROGRAM_RULES], "git-rules");
    CHECK_EQ_STR(test, brief_programs[BRIEF_PROGRAM_PUT], "install-brief");
    CHECK_EQ_U64(test, brief_program_of(BRIEF_STEP_RULES), BRIEF_PROGRAM_RULES);
    CHECK_EQ_U64(test, brief_program_of(BRIEF_STEP_STORE), BRIEF_PROGRAMS);
    CHECK_EQ_U64(test, brief_program_of(BRIEF_STEP_PUT), BRIEF_PROGRAM_PUT);
    CHECK_EQ_STR(test, brief_gh_dir, "gh");
    CHECK_EQ_STR(test, brief_mirror_dir, "mirror");
    CHECK_EQ_STR(test, brief_dir, "briefs");
    CHECK_EQ_STR(test, brief_file, "brief.md");
}

CTEST_SUITE("brief_steps",
            {"only_the_store_has_no_program", t_only_the_store_has_no_program},
            {"a_step_id_carries_the_run_and_the_step", t_a_step_id_carries_the_run_and_the_step},
            {"other_ids_are_not_brief_steps", t_other_ids_are_not_brief_steps},
            {"the_programs_places_and_hex", t_the_programs_places_and_hex})
