#include "systems/posting/system/walks/tests/posting_walk_kept.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { KEPT_PAGE = 4096, KEPT_PAGES = 20480, KEPT_ROOM = 8192, KEPT_LEVELS = 16, KEPT_NAME = 64, KEPT_PARTS = 80, KEPT_OWN = 8 };

typedef struct kept_page {
    unsigned char *bytes;
    size_t size;
} kept_page;

typedef struct kept_level {
    char story[KEPT_NAME];
    size_t start;
    uint32_t room_used;
    uint32_t places[KEPT_PAGES];
} kept_level;

static kept_page kept_pages[KEPT_PAGES];
static size_t kept_page_count;
static posting_bench_part kept_own[KEPT_OWN];
static size_t kept_own_count;
static unsigned char kept_room[KEPT_ROOM][KEPT_PAGE];
static kept_level kept_levels[KEPT_LEVELS];
static size_t kept_count;

static bool kept_cut(const posting_bench_part *part) {
    unsigned char *bytes = part->bytes;
    for (size_t offset = 0; offset < part->size; offset += KEPT_PAGE) {
        const size_t left = part->size - offset;
        if (kept_page_count == KEPT_PAGES) return false;
        kept_pages[kept_page_count] = (kept_page){.bytes = bytes + offset, .size = left < KEPT_PAGE ? left : KEPT_PAGE};
        kept_page_count += 1u;
    }
    return true;
}

static bool kept_has_pages(void) {
    static posting_bench_part parts[KEPT_PARTS];
    const posting_bench_part world = {.bytes = walk_now(), .size = sizeof *walk_now()};
    size_t count;
    bool is_whole;
    if (kept_page_count != 0u) return true;
    count = approval_kit_parts(parts, KEPT_PARTS);
    is_whole = count != 0u && kept_cut(&world);
    for (size_t index = 0; index < count && is_whole; index++) is_whole = kept_cut(&parts[index]);
    for (size_t index = 0; index < kept_own_count && is_whole; index++) is_whole = kept_cut(&kept_own[index]);
    if (!is_whole) kept_page_count = 0u;
    return is_whole;
}

void walk_kept_drop(void) {
    kept_count = 0u;
}

void walk_kept_also(void *bytes, size_t size) {
    for (size_t index = 0; index < kept_own_count; index++) {
        if (kept_own[index].bytes == bytes) return;
    }
    if (kept_own_count == KEPT_OWN) return;
    kept_own[kept_own_count] = (posting_bench_part){.bytes = bytes, .size = size};
    kept_own_count += 1u;
    kept_page_count = 0u;
    walk_kept_drop();
}

static bool kept_is_same(size_t page, uint32_t place) {
    ctest_raw(kept_pages[page].bytes, kept_pages[page].size);
    return memcmp(kept_pages[page].bytes, kept_room[place], kept_pages[page].size) == 0;
}

static bool kept_take(kept_level *level) {
    for (size_t page = 0; page < kept_page_count; page++) {
        if (kept_is_same(page, level->places[page])) continue;
        if (level->room_used + 1u == KEPT_ROOM) return false;
        level->room_used += 1u;
        level->places[page] = level->room_used;
        memcpy(kept_room[level->room_used], kept_pages[page].bytes, kept_pages[page].size);
    }
    return true;
}

void walk_kept_add(const char *story, size_t start) {
    kept_level *level = &kept_levels[kept_count < KEPT_LEVELS ? kept_count : 0u];
    if (kept_count == KEPT_LEVELS || strlen(story) >= KEPT_NAME || !kept_has_pages()) return;
    if (kept_count == 0u) memset(level, 0, sizeof *level);
    else *level = kept_levels[kept_count - 1u];
    (void)snprintf(level->story, sizeof level->story, "%s", story);
    level->start = start;
    if (kept_take(level)) kept_count += 1u;
}

static bool kept_begins(const kept_level *level, const char *story, size_t start) {
    return level->start == start && strncmp(level->story, story, strlen(level->story)) == 0;
}

bool walk_kept_back(const char *story, size_t start, size_t *played) {
    const kept_level *level;
    while (kept_count > 0u && !kept_begins(&kept_levels[kept_count - 1u], story, start)) kept_count -= 1u;
    if (kept_count == 0u) return false;
    level = &kept_levels[kept_count - 1u];
    for (size_t page = 0; page < kept_page_count; page++) {
        if (!kept_is_same(page, level->places[page])) memcpy(kept_pages[page].bytes, kept_room[level->places[page]], kept_pages[page].size);
    }
    *played = strlen(level->story);
    return true;
}

uint64_t walk_kept_sum(void) {
    static uint64_t words[KEPT_PAGE / sizeof(uint64_t)];
    uint64_t sum = 0;
    if (!kept_has_pages()) return 0u;
    for (size_t page = 0; page < kept_page_count; page++) {
        memset(words, 0, sizeof words);
        memcpy(words, kept_pages[page].bytes, kept_pages[page].size);
        ctest_raw(words, sizeof words);
        for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) sum = (sum ^ words[index]) * 0x9E3779B97F4A7C15u + (sum >> 29);
    }
    return sum;
}
