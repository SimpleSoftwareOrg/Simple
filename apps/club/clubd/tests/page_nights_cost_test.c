#include <linux/perf_event.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { NIGHTS_COST_TURNS = 3, NIGHTS_COST_MOST = 9000000 };

static const int64_t THREE_NIGHTS_ARE_OVER = 1800334800;

extern int64_t syscall(int64_t number, ...);

#if defined(__SANITIZE_ADDRESS__)
static const bool is_release = false;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
static const bool is_release = false;
#else
static const bool is_release = true;
#endif
#else
static const bool is_release = true;
#endif

static int32_t nights_cost_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE, .size = sizeof wanted, .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .disabled = 1u, .exclude_kernel = 1u, .exclude_hv = 1u};
    return (int32_t)syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static uint64_t nights_cost_least(ctest_t *test, int32_t counter, const char *target) {
    uint64_t least = UINT64_MAX;
    for (uint32_t turn = 0u; turn < NIGHTS_COST_TURNS; turn++) {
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

static void nights_cost_open(ctest_t *test, const char *target) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    hostsim_wall_set(&clubd_kit_sim, THREE_NIGHTS_ARE_OVER);
    CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
    CHECK(test, page_kit_says("Paper Lanterns") && page_kit_says("Velvet Saturday") && page_kit_says("Show earlier nights"));
}

static void nights_cost_check(ctest_t *test, const char *target) {
    int32_t counter;
    uint64_t counted;
    nights_cost_open(test, target);
    counter = nights_cost_counter();
    if (counter < 0) {
        fprintf(stderr, "no counter of instructions on this machine: the limit of %s was NOT checked\n", target);
        return;
    }
    counted = nights_cost_least(test, counter, target);
    CHECK_EQ_I64(test, close(counter), 0);
    fprintf(stderr, "%s: %llu instructions, %s\n", target, (unsigned long long)counted,
            is_release ? "limit checked" : "not a release build, limit not checked");
    CHECK(test, counted > NIGHTS_COST_MOST / 2);
    CHECK(test, !is_release || counted <= NIGHTS_COST_MOST);
}

static void t_nights_on_a_phone_stays_under_its_limit(ctest_t *test) {
    nights_cost_check(test, "/look?at=/nights&wide=412&line=38");
}

static void t_nights_on_a_desk_stays_under_its_limit(ctest_t *test) {
    nights_cost_check(test, "/look?at=/nights&wide=1200&line=80");
}

CTEST_SUITE("page_nights_cost",
            {"nights_on_a_phone_stays_under_its_limit", t_nights_on_a_phone_stays_under_its_limit},
            {"nights_on_a_desk_stays_under_its_limit", t_nights_on_a_desk_stays_under_its_limit})
