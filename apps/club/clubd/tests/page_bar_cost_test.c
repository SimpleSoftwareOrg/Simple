#include <linux/perf_event.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"

enum { BAR_COST_TURNS = 3 };

extern int64_t syscall(int64_t number, ...);

static int32_t bar_cost_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE, .size = sizeof wanted, .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .disabled = 1u, .exclude_kernel = 1u, .exclude_hv = 1u};
    return (int32_t)syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static uint64_t bar_cost_least(ctest_t *test, int32_t counter, const char *target) {
    uint64_t least = UINT64_MAX;
    for (uint32_t turn = 0u; turn < BAR_COST_TURNS; turn++) {
        uint64_t counted = 0u;
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_RESET, 0), 0);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_ENABLE, 0), 0);
        CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_DISABLE, 0), 0);
        CHECK_EQ_I64(test, read(counter, &counted, sizeof counted), sizeof counted);
        if (counted < least) least = counted;
    }
    return least;
}

static void bar_cost_measure(ctest_t *test, const char *target) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
    size_t bytes = strlen(page_kit_reply);
    int32_t counter = bar_cost_counter();
    if (counter < 0) {
        fprintf(stderr, "cost %s: %zu bytes, no counter of instructions\n", target, bytes);
        CHECK(test, bytes > 0);
        return;
    }
    uint64_t counted = bar_cost_least(test, counter, target);
    CHECK_EQ_I64(test, close(counter), 0);
    fprintf(stderr, "cost %s: %zu bytes, %llu instructions\n", target, bytes, (unsigned long long)counted);
    CHECK(test, bytes > 0 && counted > 0);
}

static void t_group_and_drink_cost(ctest_t *test) {
    bar_cost_measure(test, "/look?at=/bar/group/10&wide=412&line=38");
    bar_cost_measure(test, "/look?at=/bar/101&wide=412&line=38");
}

CTEST_SUITE("page_bar_cost", {"group_and_drink_cost", t_group_and_drink_cost})
