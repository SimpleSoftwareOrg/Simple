#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

uint64_t evtest_address_of(const void *place) {
    uint64_t address = 0;
    memcpy(&address, &place, sizeof place);
    return address;
}

enum { WORTH = 8, REST_STEPS = 8 };

evtest_page_scan evtest_pages_inside(const unsigned char *bytes, uint32_t count) {
    uint64_t address = evtest_address_of(bytes);
    return (evtest_page_scan){.start = (address + EVTEST_PAGE_BYTES - 1u) / EVTEST_PAGE_BYTES * EVTEST_PAGE_BYTES,
                              .end = (address + count) / EVTEST_PAGE_BYTES * EVTEST_PAGE_BYTES, .zero = true};
}

void evtest_pages_begin(evtest *bench) {
    evtest_page_view *pages = &bench->pages;
    pages->file = EVTEST_NO_FILE;
    pages->asked = 0;
    pages->found = 0;
    pages->steps++;
    if (pages->rest > 0) pages->rest--;
    evtest_give_back(bench);
}

void evtest_pages_end(evtest *bench) {
    evtest_page_view *pages = &bench->pages;
    if (pages->file != EVTEST_NO_FILE) evtest_sys_pages_close(pages->file);
    pages->file = EVTEST_NO_FILE;
    if (pages->steps >= EVTEST_FIRST_GIVING && pages->found < pages->asked / WORTH) pages->rest = REST_STEPS;
}

bool evtest_pages_ready(evtest_page_view *pages) {
    if (pages->file == EVTEST_NO_FILE) pages->file = evtest_sys_pages_open();
    return pages->file != EVTEST_NO_FILE;
}

static bool fits(uint64_t value, uint32_t *small) {
    if (value > UINT32_MAX) return false;
    memcpy(small, &value, sizeof *small);
    return true;
}

static bool stretch_of(const evtest_page_run *run, const evtest_page_scan *scan, uint64_t address,
                       evstep_stretch *zeros) {
    uint64_t end = run->end < scan->end ? run->end : scan->end;
    if (run->marks != EVTEST_ZERO_MARK || run->start < scan->start || end <= run->start) return false;
    return fits(run->start - address, &zeros->offset) && fits(end - run->start, &zeros->bytes);
}

static void note_answer(evtest_page_view *pages, uint32_t count, uint32_t kept) {
    const evstep_stretch *last = kept == EVTEST_ZERO_RUNS ? &pages->zeros[kept - 1u] : NULL;
    pages->asked += last == NULL ? count : last->offset + last->bytes;
    for (uint32_t row = 0; row < kept; row++) pages->found += pages->zeros[row].bytes;
}

uint32_t evtest_zeros(void *context, const unsigned char *bytes, uint32_t count, const evstep_stretch **found) {
    evtest *bench = context;
    evtest_page_view *pages = &bench->pages;
    evtest_page_scan scan = evtest_pages_inside(bytes, count);
    uint32_t number;
    uint32_t kept = 0;
    if (count < EVTEST_ASK_BYTES || pages->rest > 0 || !evtest_pages_ready(pages)) return 0;
    number = evtest_sys_pages_scan(pages->file, &scan, pages->runs, EVTEST_ZERO_RUNS);
    for (uint32_t row = 0; row < number; row++) {
        if (stretch_of(&pages->runs[row], &scan, evtest_address_of(bytes), &pages->zeros[kept])) kept++;
    }
    note_answer(pages, count, kept);
    *found = pages->zeros;
    return kept;
}
