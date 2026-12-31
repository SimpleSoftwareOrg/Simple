#include <linux/perf_event.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/clubd/clubd_page_blocks_desk.h"
#include "apps/club/clubd/tests/line_kit.h"
#include "ctest/ctest.h"

enum { COST_TURNS = 5, COST_IDLE_MARK = 12000, COST_IDLE_STATE = 20000, COST_BEGIN = 40000000 };

extern int64_t syscall(int64_t number, ...);

typedef struct cost_reads {
    ports_kfs_t files;
    uint32_t calls;
    uint64_t bytes;
} cost_reads;

static cost_reads counted;
static char cost_mark[LINE_KIT_MARK_BYTES];

static ports_kfs_err_t cost_read_all(void *context, core_str_t name, void *buffer, size_t capacity, size_t *bytes) {
    const cost_reads *reads = context;
    return reads->files.ops->read_all(reads->files.ctx, name, buffer, capacity, bytes);
}

static ports_kfs_err_t cost_read_at(void *context, core_str_t name, uint64_t offset, void *buffer, size_t capacity, size_t *bytes) {
    cost_reads *reads = context;
    const ports_kfs_err_t result = reads->files.ops->read_at(reads->files.ctx, name, offset, buffer, capacity, bytes);
    reads->calls++;
    reads->bytes += *bytes;
    return result;
}

static const ports_kfs_ops_t cost_ops = {.read_all = cost_read_all, .read_at = cost_read_at};

static root_page_log (*cost_log_below)(void *context);

static root_page_log cost_log(void *context) {
    root_page_log log = cost_log_below(context);
    counted.files = log.files;
    if (log.plan != NULL) log.files = (ports_kfs_t){.ops = &cost_ops, .ctx = &counted};
    return log;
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
    CHECK(test, line_kit_start(&clubd_root_config, "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n") && line_kit_look("/bar", "page01", cost_mark));
    cost_log_below = clubd_kit_sim.memory.pages.ports.log;
    clubd_kit_sim.memory.pages.ports.log = cost_log;
    const int32_t counter = cost_counter();
    const root_line_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports, .address = core_str_from_cstr("/bar"), .since_mark = cost_since(),
                               .person = {.number = 1, .standing = PAGELINE_KNOWN}};
    const uint64_t mark = cost_least(counter, NULL);
    const uint64_t state = cost_least(counter, &ask);
    fprintf(stderr, "line idle: mark %llu, state %llu instructions\n", (unsigned long long)mark, (unsigned long long)state);
    CHECK(test, mark <= COST_IDLE_MARK && state <= COST_IDLE_STATE);
    CHECK_EQ_U64(test, counted.calls, 0);
}

static void t_a_beginning_reads_the_head_and_the_last_group_only(ctest_t *test) {
    CHECK(test, line_kit_start(&clubd_root_config, "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n") && line_kit_look("/bar", "page01", cost_mark));
    const root_club_page *page = clubd_kit_sim.memory.pages.page;
    clubd_blocks_desk *desk = page->asks.context;
    cost_log_below = clubd_kit_sim.memory.pages.ports.log;
    clubd_kit_sim.memory.pages.ports.log = cost_log;
    memset(&counted, 0, sizeof counted);
    clubd_page_live_told(&desk->live);
    const int32_t counter = cost_counter();
    const uint64_t cost = cost_ask(counter, NULL);
    const uint64_t whole = evhost_synced_end(&clubd_kit_sim.memory.host);
    fprintf(stderr, "line begins: %llu instructions, %u reads, %llu of %llu bytes\n", (unsigned long long)cost, counted.calls,
            (unsigned long long)counted.bytes, (unsigned long long)whole);
    CHECK(test, cost <= COST_BEGIN);
    CHECK(test, counted.calls > 0 && counted.calls <= 16 && counted.bytes < whole / 10u);
}

CTEST_SUITE("page_line_cost", {"a_question_with_nothing_new_costs_nearly_nothing", t_a_question_with_nothing_new_costs_nearly_nothing},
            {"a_beginning_reads_the_head_and_the_last_group_only", t_a_beginning_reads_the_head_and_the_last_group_only})
