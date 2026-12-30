#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/brief/agents.h"
#include "systems/factory_work/run/brief/golden_42.h"
#include "systems/factory_work/run/brief/issue_42.h"
#include "systems/factory_work/run/run_brief/tests/brief_bench.h"

enum { RUN = 1000 };

static const char issue_title[] = "Save button colour";
static const char base_line[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char issue_tail[] = "gh-issuegh42";
static const char head_tail[] = "git-headmirror";
static const char rules_tail[] = "git-rulesmirror0123456789abcdef0123456789abcdef01234567\0"
                                 "0123456789abcdef0123456789abcdef01234567";
static const char put_tail[] = "install-briefbriefs/1000"
                               "abababababababababababababababababababababababababababababababab";

static unsigned char limited[BRIEF_TEXT_MAX];

static bool step_asked(uint8_t step, const char *tail, uint32_t len) {
    run_wanted fixed;
    memset(&fixed, 0, sizeof fixed);
    if (!brief_bench_wanted(tail, len, &fixed)) return false;
    if (fixed.run_id != brief_step_id(RUN, step) || fixed.task_id != BRIEF_BENCH_TASK) return false;
    if (fixed.wall_limit_ms != RUN_BRIEF_STEP_WALL_MS || fixed.stream_mask != RUN_BRIEF_STREAMS) return false;
    return fixed.program_bytes == strlen(brief_program_name(step));
}

static bool finish_step(uint8_t step) {
    uint64_t step_id = brief_step_id(RUN, step);
    if (step == BRIEF_STEP_ISSUE && brief_bench_output(step_id, brief_issue_42, brief_issue_42_len) != EVTEST_OK) {
        return false;
    }
    if (step == BRIEF_STEP_HEAD && brief_bench_output(step_id, base_line, sizeof base_line - 1u) != EVTEST_OK) {
        return false;
    }
    if (step == BRIEF_STEP_RULES && brief_bench_output(step_id, brief_agents, brief_agents_len) != EVTEST_OK) {
        return false;
    }
    return brief_bench_exit(step_id, 0, 1u) == EVTEST_OK;
}

static bool finish_until(uint8_t last) {
    for (uint8_t step = 0; step < last; step++) {
        if (!finish_step(step)) return false;
    }
    return true;
}

static bool stopped_at(uint8_t step) {
    run_brief_failed failed = {.run_id = RUN, .task_id = BRIEF_BENCH_TASK, .step = step, .reason = RUN_BRIEF_WHY_STOPPED};
    if (!brief_bench_open() || brief_bench_want(RUN, BRIEF_BENCH_ISSUE) != EVTEST_OK || !finish_until(step)) return false;
    if (brief_bench_stop(RUN) != EVTEST_OK || !brief_bench_has(RUN_BRIEF_FAILED, &failed, sizeof failed)) return false;
    return brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->state != RUN_BRIEF_SLOT_WORKING;
}

static void t_a_stop_ends_the_brief_at_every_step(ctest_t *test) {
    for (uint8_t step = BRIEF_STEP_ISSUE; step <= BRIEF_STEP_PUT; step++) {
        CHECK(test, stopped_at(step));
        if (step == BRIEF_STEP_STORE) {
            CHECK_EQ_I64(test, brief_bench_stored(RUN, IO_STORED_OK, 1u), EVTEST_OK);
        } else {
            CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, step), 0, 1u), EVTEST_OK);
        }
        CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
        CHECK_EQ_U64(test, brief_bench_kinds(RUN_CLONE_WANTED), 0u);
    }
}

static void t_a_want_asks_the_issue(ctest_t *test) {
    run_wanted fixed;
    const run_brief_slot *slot;
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, step_asked(BRIEF_STEP_ISSUE, issue_tail, sizeof issue_tail));
    memset(&fixed, 0, sizeof fixed);
    CHECK(test, brief_bench_wanted(issue_tail, sizeof issue_tail, &fixed));
    CHECK_EQ_U64(test, sizeof issue_tail, 13u);
    CHECK_EQ_U64(test, fixed.run_id, 5260204364768740328u);
    CHECK_EQ_U64(test, fixed.arg_count, 1u);
    CHECK_EQ_U64(test, fixed.args_bytes, 3u);
    CHECK_EQ_U64(test, fixed.cwd_bytes, 2u);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_PROC_START_WANTED), 1u);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_FAILED), 0u);
    slot = brief_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_BRIEF_SLOT_WORKING);
    CHECK_EQ_U64(test, slot->step, BRIEF_STEP_ISSUE);
    CHECK_EQ_U64(test, slot->issue, BRIEF_BENCH_ISSUE);
}

static void t_the_head_gives_the_base_for_the_rules(ctest_t *test) {
    run_brief_based based = {.run_id = RUN};
    uint64_t head = brief_step_id(RUN, BRIEF_STEP_HEAD);
    memcpy(based.base, base_line, RUN_BRIEF_HEX);
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, finish_step(BRIEF_STEP_ISSUE));
    CHECK(test, step_asked(BRIEF_STEP_HEAD, head_tail, sizeof head_tail - 1u));
    CHECK_EQ_I64(test, brief_bench_output(head, base_line, sizeof base_line - 1u), EVTEST_OK);
    CHECK(test, brief_bench_has(RUN_BRIEF_BASED, &based, sizeof based));
    CHECK_EQ_I64(test, brief_bench_exit(head, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, sizeof rules_tail, 97u);
    CHECK(test, step_asked(BRIEF_STEP_RULES, rules_tail, sizeof rules_tail));
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->step == BRIEF_STEP_RULES);
    CHECK(test, brief_bench_slot(RUN) != NULL && memcmp(brief_bench_slot(RUN)->base, base_line, RUN_BRIEF_HEX) == 0);
}

static void t_the_rules_store_the_brief(ctest_t *test) {
    io_blob_close ending = {.starts = 1u, .stream = brief_step_id(RUN, BRIEF_STEP_STORE), .parts = 1u,
                            .bytes = brief_golden_42_len};
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, finish_until(BRIEF_STEP_STORE));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_COMPOSE), 1u);
    CHECK(test, brief_bench_part(brief_golden_42, brief_golden_42_len & UINT32_MAX));
    CHECK(test, brief_bench_has(RUN_IO_BLOB_CLOSE, &ending, sizeof ending));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_FAILED), 0u);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->step == BRIEF_STEP_STORE);
}

static size_t golden_with(const char *line) {
    static const char before[] = "for the checks and the result.\n";
    core_str_t golden = {(const char *)brief_golden_42, brief_golden_42_len};
    size_t spot = core_str_find(golden, core_str_from_cstr(before)) + sizeof before - 1u;
    size_t len = strlen(line);
    memcpy(limited, brief_golden_42, spot);
    memcpy(limited + spot, line, len);
    memcpy(limited + spot + len, brief_golden_42 + spot, brief_golden_42_len - spot);
    return brief_golden_42_len + len;
}

static void t_the_brief_tells_the_step_limit_of_its_run(ctest_t *test) {
    size_t len = golden_with("- You have 9 steps in all; the run is stopped when you begin one more. "
                             "A step is one answer of yours with its tool calls.\n");
    CHECK(test, brief_bench_open());
    CHECK(test, brief_bench_steps(RUN, 9u));
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, finish_until(BRIEF_STEP_STORE));
    CHECK(test, brief_bench_part(limited, len & UINT32_MAX));
}

static void t_the_brief_names_the_issue_by_its_title(ctest_t *test) {
    static unsigned char titled[RUN_BRIEF_TITLED_BYTES + sizeof issue_title - 1u];
    run_brief_titled event = {.run_id = RUN, .title_bytes = sizeof issue_title - 1u};
    memcpy(titled, &event, sizeof event);
    memcpy(titled + sizeof event, issue_title, sizeof issue_title - 1u);
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, finish_until(BRIEF_STEP_STORE));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_TITLED), 1u);
    CHECK(test, brief_bench_has(RUN_BRIEF_TITLED, titled, sizeof titled));
}

static void t_the_put_asks_the_clone(ctest_t *test) {
    run_brief_ready ready = {.run_id = RUN, .task_id = BRIEF_BENCH_TASK, .bytes = brief_golden_42_len & UINT32_MAX,
                             .issue = BRIEF_BENCH_ISSUE};
    run_clone_wanted asked = {.run_id = RUN, .task_id = BRIEF_BENCH_TASK, .wall_limit_ms = BRIEF_BENCH_WALL};
    run_wanted fixed;
    memset(ready.hash, BRIEF_BENCH_HASH_FILL, sizeof ready.hash);
    memcpy(ready.base, base_line, RUN_BRIEF_HEX);
    memcpy(asked.base, base_line, RUN_CLONE_HEX);
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, finish_until(BRIEF_STEP_STORE));
    CHECK_EQ_I64(test, brief_bench_stored(RUN, IO_STORED_OK, brief_golden_42_len & UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, sizeof put_tail, 89u);
    CHECK(test, step_asked(BRIEF_STEP_PUT, put_tail, sizeof put_tail));
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_PUT), 0, 0u), EVTEST_OK);
    CHECK(test, brief_bench_has(RUN_BRIEF_READY, &ready, sizeof ready));
    CHECK(test, brief_bench_has(RUN_CLONE_WANTED, &asked, sizeof asked));
    CHECK(test, brief_bench_wanted("git-cloneruns/1000", 18u, &fixed));
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->state == RUN_BRIEF_SLOT_DONE);
}

CTEST_SUITE("run_brief",
            {"the_brief_tells_the_step_limit_of_its_run", t_the_brief_tells_the_step_limit_of_its_run},
            {"a_stop_ends_the_brief_at_every_step", t_a_stop_ends_the_brief_at_every_step},
            {"a_want_asks_the_issue", t_a_want_asks_the_issue},
            {"the_head_gives_the_base_for_the_rules", t_the_head_gives_the_base_for_the_rules},
            {"the_rules_store_the_brief", t_the_rules_store_the_brief},
            {"the_brief_names_the_issue_by_its_title", t_the_brief_names_the_issue_by_its_title},
            {"the_put_asks_the_clone", t_the_put_asks_the_clone})
