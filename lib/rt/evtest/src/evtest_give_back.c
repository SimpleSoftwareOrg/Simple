#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

enum { NEXT_AFTER_USE = 2, NEXT_AFTER_WASTE = 4 };

typedef uint64_t (*run_fn)(unsigned char *bytes, uint64_t count);

static bool page_zero(const unsigned char *page) {
    static const unsigned char blank[EVTEST_PAGE_BYTES];
    return memcmp(page, blank, EVTEST_PAGE_BYTES) == 0;
}

static uint64_t drop_pages(unsigned char *bytes, uint64_t count) {
    if (count == 0 || !evtest_sys_pages_drop(bytes, count)) return 0;
    for (uint64_t index = 0; index < count; index += EVTEST_PAGE_BYTES) {
        if (!page_zero(bytes + index)) memset(bytes + index, 0, EVTEST_PAGE_BYTES);
    }
    return count;
}

static uint64_t drop_zero_pages(unsigned char *bytes, uint64_t count) {
    uint64_t dropped = 0;
    uint64_t first = 0;
    for (uint64_t index = 0; index < count; index += EVTEST_PAGE_BYTES) {
        if (page_zero(bytes + index)) continue;
        dropped += drop_pages(bytes + first, index - first);
        first = index + EVTEST_PAGE_BYTES;
    }
    if (first < count) dropped += drop_pages(bytes + first, count - first);
    return dropped;
}

static uint64_t count_bytes(unsigned char *bytes, uint64_t count) {
    (void)bytes;
    return count;
}

static uint64_t over_used_pages(evtest_page_view *pages, const evplan_instance *found, run_fn each) {
    unsigned char *state = found->state;
    evtest_page_scan scan = evtest_pages_inside(state, found->module->state_bytes);
    uint32_t number = EVTEST_ZERO_RUNS;
    uint64_t sum = 0;
    scan.zero = false;
    while (number == EVTEST_ZERO_RUNS && scan.start < scan.end) {
        number = evtest_sys_pages_scan(pages->file, &scan, pages->runs, EVTEST_ZERO_RUNS);
        for (uint32_t row = 0; row < number; row++) {
            const evtest_page_run *run = &pages->runs[row];
            if (run->start < scan.start || run->end > scan.end || run->end <= run->start) return sum;
            sum += each(state + (run->start - evtest_address_of(state)), run->end - run->start);
            scan.start = run->end;
        }
    }
    return sum;
}

static uint64_t over_states(evtest *bench, run_fn each) {
    uint16_t count = evplan_instance_count(&bench->plan, EVTEST_SYSTEM);
    uint64_t sum = 0;
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, number);
        if (found == NULL || found->module == NULL || found->state == NULL) continue;
        if (found->module->state_bytes < EVTEST_ASK_BYTES || !evtest_pages_ready(&bench->pages)) continue;
        sum += over_used_pages(&bench->pages, found, each);
    }
    return sum;
}

static bool was_waste(const evtest_page_view *pages, uint64_t used) {
    return pages->given > 0 && used >= pages->left + pages->given / 2u;
}

void evtest_give_back(evtest *bench) {
    evtest_page_view *pages = &bench->pages;
    uint64_t used;
    if (pages->due == 0) pages->due = EVTEST_FIRST_GIVING;
    if (pages->steps != pages->due) return;
    used = over_states(bench, count_bytes);
    if (was_waste(pages, used)) {
        pages->given = 0;
        pages->due = pages->steps * NEXT_AFTER_WASTE;
        return;
    }
    pages->given = over_states(bench, drop_zero_pages);
    pages->left = used - pages->given;
    pages->due = pages->steps * NEXT_AFTER_USE;
    if (pages->given > 0) pages->rest = 0;
}
