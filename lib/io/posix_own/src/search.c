#include <string.h>

#include "lib/io/posix_own/src/own_internal.h"

enum { BLOCK_PAGES = 16, BLOCK_WORDS = BLOCK_PAGES * POWN_PAGE / sizeof(uintptr_t), MARKS = 256, MARKS_A_PAGE = 64 };
enum { MARK_IN_MEMORY = 62, MARK_CHANGED = 55 };

typedef struct own_room {
    _Alignas(POWN_PAGE) uintptr_t words[BLOCK_WORDS];
    uint64_t marks[MARKS];
    pown_maps maps;
    char text[POWN_MAP_TEXT];
} own_room;

typedef struct look {
    pown_search *search;
    uintptr_t here;
    uint64_t pages_left;
    bool only_changed;
} look;

static own_room room;
static uintptr_t floor_of_the_loop;
static _Alignas(POWN_PAGE) volatile unsigned char probe[POWN_PAGE];

uintptr_t pown_address(const void *place) {
    uintptr_t address = 0;
    memcpy(&address, &place, sizeof address);
    return address;
}

bool pown_holds(const void *start, size_t bytes, uintptr_t address) {
    return address - pown_address(start) < bytes;
}

static uintptr_t probe_address(void) {
    const volatile unsigned char *place = probe;
    uintptr_t address = 0;
    memcpy(&address, &place, sizeof address);
    return address;
}

static uintptr_t page_of(uintptr_t place) {
    return place / POWN_PAGE * POWN_PAGE;
}

static bool lies_in(pown_span span, uintptr_t address) {
    return address >= span.start && address < span.end;
}

static bool is_wanted_page(const look *now, uintptr_t page, uint64_t mark) {
    const pown_span file = now->search->file;
    if (mark >> MARK_IN_MEMORY == 0 || pown_holds(&room, sizeof room, page)) return false;
    if (page >= page_of(file.start) && page < file.end) return false;
    return !now->only_changed || (mark >> MARK_CHANGED & 1u) != 0;
}

static bool is_meant(const look *now, uintptr_t place, uintptr_t address) {
    const pown_search *search = now->search;
    if (pown_holds(search, sizeof *search, place) || lies_in((pown_span){page_of(now->here), now->here}, place)) return false;
    for (uint32_t index = 0; index < search->part_count; index++) {
        if (lies_in(search->parts[index], address)) return !room.maps.shadowed || address != search->parts[index].start;
    }
    return false;
}

static bool holds(uint64_t count, pown_span file) {
    const uintptr_t size = file.end - file.start;
    bool found = false;
    for (uint64_t index = 0; index < count; index++) found |= room.words[index] - file.start < size;
    return found;
}

static pown_result search_run(look *now, pown_span run) {
    pown_search *search = now->search;
    const uint64_t count = (run.end - run.start) / sizeof(uintptr_t);
    if (!pown_sys_read_memory(run.start, room.words, run.end - run.start)) return POWN_FAILED;
    search->words += count;
    if (!holds(count, search->file)) return POWN_NOTHING;
    for (uint64_t index = 0; index < count; index++) {
        const uintptr_t place = run.start + index * sizeof(uintptr_t);
        if (!lies_in(search->file, room.words[index]) || !is_meant(now, place, room.words[index])) continue;
        search->where = place;
        search->found = room.words[index];
        return POWN_FOUND;
    }
    return POWN_NOTHING;
}

static uint64_t run_from(const look *now, uintptr_t start, uint64_t first, uint64_t count) {
    uint64_t last = first;
    while (last < count && last - first < BLOCK_PAGES && is_wanted_page(now, start + last * POWN_PAGE, room.marks[last])) last++;
    return last;
}

static pown_result search_block(look *now, pown_span *left) {
    const uint64_t pages = (left->end - left->start) / POWN_PAGE;
    const uint64_t count = pages < MARKS ? pages : MARKS;
    uint64_t cost = 1u + count / MARKS_A_PAGE;
    pown_result result = POWN_NOTHING;
    if (!pown_sys_read_marks(left->start / POWN_PAGE * sizeof room.marks[0], room.marks, count * sizeof room.marks[0])) return POWN_FAILED;
    for (uint64_t first = 0; first < count && result == POWN_NOTHING; first++) {
        const uint64_t last = run_from(now, left->start, first, count);
        if (last == first) continue;
        result = search_run(now, (pown_span){left->start + first * POWN_PAGE, left->start + last * POWN_PAGE});
        cost += last - first;
        first = last - 1u;
    }
    left->start += count * POWN_PAGE;
    now->pages_left -= cost < now->pages_left ? cost : now->pages_left;
    return result;
}

static pown_result search_span(look *now, pown_span left) {
    pown_result result = POWN_NOTHING;
    while (left.start < left.end && result == POWN_NOTHING) {
        if (now->pages_left == 0) {
            now->search->place = left.start;
            return POWN_GOING;
        }
        result = search_block(now, &left);
    }
    return result;
}

static bool is_left_out(const look *now, uint32_t index) {
    if (!room.maps.shadowed) return false;
    return !room.maps.named[index] || (index == room.maps.stack && !lies_in(room.maps.spans[index], now->here));
}

__attribute__((noinline)) static pown_result search_first(look *now) {
    pown_result result = POWN_NOTHING;
    now->pages_left = POWN_TURN_PAGES;
    for (uint32_t index = 0; index < room.maps.count && result == POWN_NOTHING; index++) {
        pown_span span = room.maps.spans[index];
        if (is_left_out(now, index) || lies_in(span, now->here) || span.end <= now->search->place) continue;
        if (span.start < now->search->place) span.start = now->search->place;
        result = search_span(now, span);
    }
    if (result != POWN_NOTHING) return result;
    now->search->place = UINTPTR_MAX;
    return POWN_GOING;
}

__attribute__((noinline)) static pown_result search_last(look *now) {
    const uint64_t before = now->search->words;
    pown_result result = POWN_NOTHING;
    now->pages_left = UINT64_MAX;
    for (uint32_t index = 0; index < room.maps.count && result == POWN_NOTHING; index++) {
        pown_span span = room.maps.spans[index];
        const bool live = lies_in(span, now->here);
        if (is_left_out(now, index)) continue;
        if (live) span.start = page_of(now->here);
        now->only_changed = now->search->marked && !live;
        result = search_span(now, span);
    }
    now->search->last_words = now->search->words - before;
    return result;
}

__attribute__((noinline)) void pown_mark(void) {
    const bool kept = pown_sys_registers();
    floor_of_the_loop = kept ? pown_address(&kept) : 0;
}

__attribute__((noinline)) static uintptr_t stack_here(void) {
    const uintptr_t deepest = 0;
    return pown_address(&deepest);
}

static bool mark_stands(uintptr_t place) {
    return room.maps.stack < room.maps.count && lies_in(room.maps.spans[room.maps.stack], place) && place > stack_here();
}

static bool begin_look(look *now) {
    size_t length = 0;
    const bool alone = pown_opened() && pown_sys_alone();
    const bool read = alone && pown_sys_maps(room.text, sizeof room.text, &length);
    now->search->maps_bytes = length;
    now->search->maps_full = alone && length >= POWN_MAP_MOST;
    if (!read) return false;
    if (pown_maps_read(&room.maps, room.text, length)) return room.maps.shadowed || mark_stands(now->here);
    now->search->maps_full = now->search->maps_full || room.maps.count == POWN_MAPS;
    return false;
}

pown_result pown_turn(pown_search *search) {
    look now = {.search = search, .here = floor_of_the_loop};
    pown_result result = POWN_FAILED;
    if (begin_look(&now)) result = search->place < UINTPTR_MAX ? search_first(&now) : search_last(&now);
    search->narrow = room.maps.shadowed;
    return result;
}

static bool probe_changed(void) {
    uint64_t mark = 0;
    const uintptr_t page = probe_address() / POWN_PAGE;
    return pown_sys_read_marks(page * sizeof mark, &mark, sizeof mark) && (mark >> MARK_CHANGED & 1u) != 0;
}

static bool changes_are_marked(void) {
    probe[0]++;
    if (!pown_sys_unmark() || probe_changed()) return false;
    probe[0]++;
    return probe_changed();
}

pown_result pown_begin(pown_search *search) {
    const bool opened = pown_opened();
    search->marked = opened && changes_are_marked();
    search->place = search->marked ? 0 : UINTPTR_MAX;
    search->where = 0;
    search->found = 0;
    search->words = 0;
    search->last_words = 0;
    return opened && search->file.start < search->file.end && search->part_count > 0 && search->part_count <= POWN_PARTS ? POWN_GOING : POWN_FAILED;
}
