#include <linux/perf_event.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"
#include "lib/rt/evplan/evplan.h"

enum {
    COST_TURNS = 5,
    COST_INNER_LOOPS = 1000,
    COST_IDLE_BOUND = 4000,
    COST_NOTE_BOUND = 400,
    COST_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON
};

extern int64_t syscall(int64_t number, ...);

static clubd_pagewatch cost_watch;
static keycard_ask cost_keys;

static int32_t cost_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE,
                                     .size = sizeof wanted,
                                     .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .disabled = 1u,
                                     .exclude_kernel = 1u,
                                     .exclude_hv = 1u};
    return (int32_t)syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static bool cost_setup(int64_t now_utc) {
    clubd_pagewatch_world world;
    cost_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60};
    cost_keys.entries[0] = "telegram-bot-token-test";
    cost_keys.held[0] = KEYCARD_HELD_THERE;
    if (!till_kit_club("PAGE_BLOCKS=on\nPAGE_OFF=system-on\n")) return false;
    world = (clubd_pagewatch_world){.host = &clubd_kit_sim.memory.host,
                                    .plan = clubd_plan_held(),
                                    .ports = &clubd_kit_sim.memory.pages.ports,
                                    .keys = &cost_keys,
                                    .now_utc = now_utc,
                                    .off_bits = COST_OFF_SYSTEM_ON,
                                    .has_keys = true};
    return clubd_pagewatch_init(&cost_watch, &world);
}

static uint64_t cost_measure_idle(ctest_t *test, int32_t counter, const char *address, int64_t now_utc) {
    uint64_t least = UINT64_MAX;
    uint64_t since = clubd_pagewatch_now(&cost_watch);
    clubd_pagewatch_ask ask = {.host = &clubd_kit_sim.memory.host,
                               .ports = &clubd_kit_sim.memory.pages.ports,
                               .address = core_str_from_cstr(address),
                               .since = since,
                               .now_utc = now_utc,
                               .person = 1,
                               .by_minute = true};
    for (uint32_t turn = 0; turn < COST_TURNS; turn++) {
        uint64_t counted = 0;
        clubd_pagewatch_verdict verdict = CLUBD_PAGEWATCH_CHANGED;
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_RESET, 0), 0);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_ENABLE, 0), 0);
        for (uint32_t loop = 0; loop < COST_INNER_LOOPS; loop++) {
            verdict = clubd_pagewatch_state(&cost_watch, &ask);
        }
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_DISABLE, 0), 0);
        CHECK_EQ_I64(test, read(counter, &counted, sizeof counted), sizeof counted);
        CHECK_EQ_U64(test, verdict, CLUBD_PAGEWATCH_SAME);
        if (counted < least) least = counted;
    }
    return least / COST_INNER_LOOPS;
}

static uint16_t cost_find_one_fold_kind(uint16_t system) {
    const evplan *plan = &clubd_kit_sim.memory.host.plan;
    const evplan_system *layout = &plan->systems[system];
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint16_t index = 0; index < layout->scope_entries[scope]; index++) {
            uint16_t kind = core_at_most_u16((uint32_t)scope * EV_SCOPE_KINDS + index, UINT16_MAX);
            const evplan_kind *row = evplan_kind_of(plan, system, kind);
            if (row != NULL && row->fold_count == 1) return kind;
        }
    }
    return 1u;
}

static uint64_t cost_measure_note(ctest_t *test, int32_t counter) {
    uint64_t least = UINT64_MAX;
    uint16_t kind = cost_find_one_fold_kind(CLUB_MONEY);
    uint64_t seq = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY);
    for (uint32_t turn = 0; turn < COST_TURNS; turn++) {
        uint64_t counted = 0;
        bool noted = false;
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_RESET, 0), 0);
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_ENABLE, 0), 0);
        for (uint32_t loop = 0; loop < COST_INNER_LOOPS; loop++) {
            noted = clubd_pagewatch_note(&cost_watch, CLUB_MONEY, kind, seq);
            seq++;
        }
        CHECK_EQ_I64(test, ioctl(counter, PERF_EVENT_IOC_DISABLE, 0), 0);
        CHECK_EQ_I64(test, read(counter, &counted, sizeof counted), sizeof counted);
        CHECK(test, noted);
        if (counted < least) least = counted;
    }
    return least / COST_INNER_LOOPS;
}

static void t_idle_question_and_note_cost(ctest_t *test) {
    static const char *const addresses[] = {"/", "/bar/group/10", "/bar/101", "/posts", "/system"};
    int64_t now_utc = 1800075000;
    int32_t counter;
    uint64_t note_insns;
    CHECK(test, cost_setup(now_utc));
    counter = cost_counter();
    if (counter < 0) {
        fprintf(stderr, "pagewatch cost: no counter of instructions\n");
        CHECK(test, clubd_pagewatch_now(&cost_watch) != 0);
        return;
    }
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        uint64_t insns = cost_measure_idle(test, counter, addresses[index], now_utc);
        fprintf(stderr, "pagewatch idle %s: %llu instructions\n", addresses[index], (unsigned long long)insns);
        CHECK(test, insns > 0 && insns <= COST_IDLE_BOUND);
    }
    note_insns = cost_measure_note(test, counter);
    fprintf(stderr, "pagewatch note: %llu instructions\n", (unsigned long long)note_insns);
    CHECK(test, note_insns > 0 && note_insns <= COST_NOTE_BOUND);
    CHECK_EQ_I64(test, close(counter), 0);
}

CTEST_SUITE("clubd_pagewatch_cost", {"idle_question_and_note_cost", t_idle_question_and_note_cost})
