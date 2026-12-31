#include <linux/perf_event.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/clubd/clubd_page_blocks_desk.h"
#include "apps/club/clubd/tests/line_kit.h"
#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"

enum { COST_TURNS = 5, COST_IDLE_MARK = 12000, COST_IDLE_STATE = 20000, COST_BEGIN = 40000000, COST_BEGIN_CALLS = 16, COST_BEGIN_SHARE = 10 };

extern int64_t syscall(int64_t number, ...);

static simfs_t *cost_disk;
static simfs_watch cost_calls;
static uint64_t cost_bytes_before;
static char cost_mark[LINE_KIT_MARK_BYTES];

static bool cost_ready(void) {
    return line_kit_start(&clubd_root_config, "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n") && line_kit_look("/bar", "page01", cost_mark);
}

static void cost_count(void) {
    cost_disk = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA).ctx;
    cost_calls = (simfs_watch){.fail_kind = SIMFS_WATCH_ANY};
    cost_bytes_before = simfs_bytes_read(cost_disk);
    simfs_watch_set(cost_disk, &cost_calls);
}

static int32_t cost_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE, .size = sizeof wanted, .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .disabled = 1u, .exclude_kernel = 1u, .exclude_hv = 1u};
    return (int32_t)syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static uint64_t cost_ask(int32_t counter, const root_line_ask *ask) {
    const root_club_page *page = clubd_kit_sim.memory.pages.page;
    uint64_t instructions = 0;
    uint64_t mark = 0;
    pageline_state state = PAGELINE_PAGE_SAME;
    if (counter >= 0 && (ioctl(counter, PERF_EVENT_IOC_RESET, 0) != 0 || ioctl(counter, PERF_EVENT_IOC_ENABLE, 0) != 0)) return UINT64_MAX;
    if (ask == NULL) mark = page->line->mark(page->asks.context, &clubd_kit_sim.memory.pages.ports);
    else state = page->line->state(page->asks.context, ask);
    if (counter < 0) return 0;
    if (ioctl(counter, PERF_EVENT_IOC_DISABLE, 0) != 0 || read(counter, &instructions, sizeof instructions) != sizeof instructions) return UINT64_MAX;
    return (ask == NULL ? mark != 0 : state == PAGELINE_PAGE_SAME) ? instructions : UINT64_MAX;
}

static uint64_t cost_least(int32_t counter, const root_line_ask *ask) {
    uint64_t least = UINT64_MAX;
    for (uint32_t turn = 0; turn < COST_TURNS; turn++) {
        const uint64_t cost = cost_ask(counter, ask);
        if (cost < least) least = cost;
    }
    return least;
}

static uint64_t cost_since(void) {
    uint64_t since = 0;
    for (const char *digit = cost_mark; *digit != '\0'; digit++) since = since * 10u + (uint64_t)(*digit - '0');
    return since;
}

static void t_a_question_with_nothing_new_costs_nearly_nothing(ctest_t *test) {
    CHECK(test, cost_ready());
    cost_count();
    const int32_t counter = cost_counter();
    const root_line_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports, .address = core_str_from_cstr("/bar"), .since_mark = cost_since(),
                               .person = {.number = 1, .standing = PAGELINE_KNOWN}};
    const uint64_t mark = cost_least(counter, NULL);
    const uint64_t state = cost_least(counter, &ask);
    fprintf(stderr, "line idle: mark %llu, state %llu instructions\n", (unsigned long long)mark, (unsigned long long)state);
    CHECK(test, mark <= COST_IDLE_MARK && state <= COST_IDLE_STATE);
    CHECK_EQ_U64(test, cost_calls.seen, 0);
}

static void t_a_beginning_reads_the_head_and_the_last_group_only(ctest_t *test) {
    CHECK(test, cost_ready());
    clubd_blocks_desk *desk = clubd_kit_sim.memory.pages.page->asks.context;
    clubd_page_live_told(&desk->live);
    cost_count();
    const uint64_t cost = cost_ask(cost_counter(), NULL);
    const uint64_t bytes = simfs_bytes_read(cost_disk) - cost_bytes_before;
    const uint64_t whole = evhost_synced_end(&clubd_kit_sim.memory.host);
    fprintf(stderr, "line begins: %llu instructions, %u calls, %llu of %llu bytes\n", (unsigned long long)cost, cost_calls.seen,
            (unsigned long long)bytes, (unsigned long long)whole);
    CHECK(test, cost <= COST_BEGIN);
    CHECK(test, bytes > 0 && cost_calls.seen <= COST_BEGIN_CALLS && bytes < whole / COST_BEGIN_SHARE);
}

CTEST_SUITE("page_line_cost", {"a_question_with_nothing_new_costs_nearly_nothing", t_a_question_with_nothing_new_costs_nearly_nothing},
            {"a_beginning_reads_the_head_and_the_last_group_only", t_a_beginning_reads_the_head_and_the_last_group_only})
