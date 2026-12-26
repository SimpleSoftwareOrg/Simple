#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench bounds_bench;
static evwire_report bounds_report;

static uint64_t inbox_max_step_bound(const evplan *plan) {
    uint64_t highest = evplan_step_bound(plan, 0, EV_KIND_STARTED, false);
    uint64_t refusal = evplan_step_bound(plan, 0, EV_KIND_STEP_REFUSED, true);
    if (refusal > highest) highest = refusal;
    for (uint16_t index = 0; index < inbox_system.input_count; index++) {
        uint64_t bound = evplan_step_bound(plan, 0, inbox_system.inputs[index].kind, false);
        if (bound > highest) highest = bound;
    }
    return highest;
}

static uint64_t inbox_next_pow2(uint64_t value) {
    uint64_t power = 1;
    while (power < value) power *= 2;
    return power;
}

static void t_inbox_plan_sizes_pinned(ctest_t *test) {
    evplan_counts counts = {0};
    CHECK(test, inbox_bench_open(&bounds_bench, EVWIRE_STRICT, &bounds_report));
    CHECK(test, evplan_need(&bounds_bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, 200);
    CHECK_EQ_U64(test, counts.refs, 259);
    CHECK_EQ_U64(test, counts.instances, 24);
}

static void inbox_check_bound_fits(ctest_t *test, uint64_t bound) {
    CHECK(test, bound > 0);
    CHECK(test, bound < INBOX_STEP_BYTES);
}

static void t_inbox_step_bounds_fit_budget(ctest_t *test) {
    uint64_t highest;
    uint64_t sources_tick;
    uint64_t answered;
    uint64_t hook_received;
    uint64_t mail_tick;
    CHECK(test, inbox_bench_open(&bounds_bench, EVWIRE_STRICT, &bounds_report));
    highest = inbox_max_step_bound(&bounds_bench.plan);
    sources_tick = evplan_step_bound(&bounds_bench.plan, 0, SOURCES_CLOCK_TICK, false);
    answered = evplan_step_bound(&bounds_bench.plan, 0, SOURCES_OUTCALL_ANSWERED, false);
    hook_received = evplan_step_bound(&bounds_bench.plan, 0, SOURCES_HOOKS_RECEIVED, false);
    mail_tick = evplan_step_bound(&bounds_bench.plan, 0, MAIL_CLOCK_TICK, false);
    inbox_check_bound_fits(test, sources_tick);
    inbox_check_bound_fits(test, answered);
    inbox_check_bound_fits(test, hook_received);
    inbox_check_bound_fits(test, mail_tick);
    CHECK(test, highest + 80 <= INBOX_STEP_BYTES);
    CHECK_EQ_U64(test, inbox_next_pow2(highest + 80), INBOX_STEP_BYTES);
}

static void t_inbox_size_holds_largest_input(ctest_t *test) {
    uint32_t largest;
    CHECK(test, inbox_bench_open(&bounds_bench, EVWIRE_STRICT, &bounds_report));
    largest = evplan_largest_input(&bounds_bench.plan, 0);
    CHECK(test, largest > 0);
    CHECK(test, largest <= inbox_system.inbox_bytes);
    CHECK_EQ_U64(test, largest, 65512);
}

CTEST_SUITE("inbox_bounds",
            {"inbox_plan_sizes_pinned", t_inbox_plan_sizes_pinned},
            {"inbox_step_bounds_fit_budget", t_inbox_step_bounds_fit_budget},
            {"inbox_size_holds_largest_input", t_inbox_size_holds_largest_input})
