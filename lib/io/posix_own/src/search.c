#include <string.h>

#include "lib/io/posix_own/src/own_internal.h"

enum { BLOCK_PAGES = 16, BLOCK_WORDS = BLOCK_PAGES * POWN_PAGE / sizeof(uintptr_t), MARK_IN_MEMORY = 62 };

typedef struct block {
    _Alignas(POWN_PAGE) uintptr_t words[BLOCK_WORDS];
} block;

static block room;

uintptr_t pown_address(const void *place) {
    uintptr_t address = 0;
    memcpy(&address, &place, sizeof address);
    return address;
}

bool pown_holds(const void *start, size_t bytes, uintptr_t address) {
    return address - pown_address(start) < bytes;
}

static uint32_t touched_pages(const pown_reader *reader, pown_span left, uint64_t *marks) {
    uint64_t pages = (left.end - left.start + POWN_PAGE - 1u) / POWN_PAGE;
    uint32_t count = pages < BLOCK_PAGES ? (uint32_t)pages : BLOCK_PAGES;
    if (!pown_sys_read(reader->marks, left.start / POWN_PAGE * sizeof *marks, marks, count * sizeof *marks)) return 0;
    for (uint32_t index = 0; index < count; index++) {
        marks[index] = pown_holds(&room, sizeof room, left.start + index * (uintptr_t)POWN_PAGE) ? 0 : marks[index] >> MARK_IN_MEMORY;
    }
    return count;
}

static bool holds(const uintptr_t *words, uint32_t count, pown_span wanted) {
    const uintptr_t size = wanted.end - wanted.start;
    bool found = false;
    for (uint32_t index = 0; index < count; index++) found |= words[index] - wanted.start < size;
    return found;
}

static uint32_t first_in(const uintptr_t *words, uint32_t count, pown_span wanted) {
    uint32_t index = 0;
    while (index < count && words[index] - wanted.start >= wanted.end - wanted.start) index++;
    return index;
}

static pown_result search_run(const pown_reader *reader, pown_span run, pown_span wanted, pown_report *report) {
    uint32_t count = (uint32_t)((run.end - run.start) / sizeof(uintptr_t));
    if (!pown_sys_read(reader->memory, run.start, room.words, run.end - run.start)) return POWN_FAILED;
    report->words += count;
    if (!holds(room.words, count, wanted)) return POWN_NOTHING;
    report->where = run.start + first_in(room.words, count, wanted) * sizeof(uintptr_t);
    return POWN_FOUND;
}

static uint32_t run_from(const uint64_t *marks, uint32_t first, uint32_t count) {
    uint32_t last = first;
    while (last < count && marks[last] != 0) last++;
    return last;
}

static pown_result search_block(const pown_reader *reader, pown_span *left, pown_span wanted, pown_report *report) {
    uint64_t marks[BLOCK_PAGES];
    uint32_t count = touched_pages(reader, *left, marks);
    pown_result result = count > 0 ? POWN_NOTHING : POWN_FAILED;
    for (uint32_t first = 0; first < count && result == POWN_NOTHING; first++) {
        uint32_t last = run_from(marks, first, count);
        pown_span run = {left->start + first * (uintptr_t)POWN_PAGE, left->start + last * (uintptr_t)POWN_PAGE};
        if (last == first) continue;
        result = search_run(reader, run, wanted, report);
        first = last;
    }
    left->start += (uintptr_t)count * POWN_PAGE;
    return result;
}

static pown_result search_all(const pown_reader *reader, const pown_segments *segments, pown_span wanted, pown_report *report) {
    pown_result result = POWN_NOTHING;
    for (uint32_t index = 0; index < segments->count && result == POWN_NOTHING; index++) {
        pown_span left = segments->spans[index];
        left.start = left.start / POWN_PAGE * POWN_PAGE;
        while (left.start < left.end && result == POWN_NOTHING) result = search_block(reader, &left, wanted, report);
    }
    return result;
}

pown_result pown_search(pown_span wanted, pown_report *report) {
    pown_segments segments;
    pown_reader reader;
    pown_result result = POWN_FAILED;
    *report = (pown_report){.words = 0};
    if (wanted.start >= wanted.end) return POWN_FAILED;
    if (pown_sys_open(&reader) && pown_sys_segments(&segments)) result = search_all(&reader, &segments, wanted, report);
    pown_sys_close(&reader);
    memset(&room, 0, sizeof room);
    return result;
}
