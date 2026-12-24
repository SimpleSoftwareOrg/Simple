#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { RUN = 10, SEEN_BYTES = 4096 };

static run_ledger_book book;
static char seen[2][SEEN_BYTES];

static bool said_of(uint16_t tool, uint32_t which, const char *args, char *into) {
    core_str_t said = {.ptr = NULL, .len = 0};
    if (run_tools_bench_call(tool, which, args) != EVTEST_OK) return false;
    if (!run_tools_bench_said(which, 0, &said) || said.len >= SEEN_BYTES) return false;
    memcpy(into, said.ptr, said.len);
    into[said.len] = '\0';
    return true;
}

static bool one_ended_run(void) {
    if (!run_tools_bench_open(false)) return false;
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = (run_ledger_row){.run_id = RUN, .issue = 1, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD,
                                    .outcome = RUN_AGENT_CRASHED, .cause = RUN_AGENT_CAUSE_LOST};
    return run_tools_bench_rows(&book);
}

static bool shows_one_end(uint16_t tool, const char *args) {
    static const uint16_t ends[] = {RUN_LOST, RUN_PROC_UNKNOWN, RUN_LOST};
    if (!one_ended_run() || run_tools_bench_end(ends[0], RUN) != EVTEST_OK) return false;
    if (!said_of(tool, 1u, args, seen[0])) return false;
    for (uint32_t index = 1; index < sizeof ends / sizeof ends[0]; index++) {
        if (run_tools_bench_end(ends[index], RUN) != EVTEST_OK || run_tools_bench_outputs() != 0u) return false;
        if (!said_of(tool, 1u + index, args, seen[1]) || strcmp(seen[0], seen[1]) != 0) return false;
    }
    return strstr(seen[0], "10") != NULL;
}

static void t_the_run_list_shows_one_end(ctest_t *test) {
    CHECK(test, shows_one_end(RUN_TOOLS_RUNS, "{}"));
}

static void t_the_status_answer_shows_one_end(ctest_t *test) {
    CHECK(test, shows_one_end(RUN_TOOLS_RUN, "{\"run\":10}"));
}

CTEST_SUITE("run_tools_ends",
            {"the_run_list_shows_one_end", t_the_run_list_shows_one_end},
            {"the_status_answer_shows_one_end", t_the_status_answer_shows_one_end})
