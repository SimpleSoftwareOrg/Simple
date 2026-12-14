#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { WORD_BYTES = sizeof(uint64_t) };


static uint64_t range_sum(const evstep_near *near, const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    evstep_cache cache = {near->room.pages, near->room.page_count};
    if (cache.pages == NULL || cache.count == 0) return evstep_lifted_sum(bytes, count, first_word);
    return evstep_cached_sum(&cache, bytes, count, first_word);
}

static uint64_t watch_sum(const evstep_near *near, const evstep_watch *watch) {
    return range_sum(near, watch->state, watch->bytes, 0);
}

uint64_t evstep_span_sum(const evstep_near *near, const evstep_watch *watch, const evstep_span *span) {
    uint32_t first = span->offset - span->offset % WORD_BYTES;
    uint32_t end = span->offset + span->bytes;
    uint32_t last = end % WORD_BYTES == 0 ? end : end + (WORD_BYTES - end % WORD_BYTES);
    if (last > watch->bytes) last = watch->bytes;
    return range_sum(near, watch->state + first, last - first, first / WORD_BYTES);
}

static bool below(const evstep_watch *left, const evstep_watch *right) {
    return left->state < right->state;
}

static void place(evstep_near *near, evstep_watch watch) {
    uint32_t index = near->count;
    while (index > 0 && below(&watch, &near->watches[index - 1u])) {
        near->watches[index] = near->watches[index - 1u];
        index--;
    }
    near->watches[index] = watch;
    near->count++;
}

static bool take_system(evstep_near *near, const evplan *plan, uint16_t system) {
    uint16_t count = evplan_instance_count(plan, system);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const ev_module *module = instance == NULL ? NULL : instance->module;
        if (module == NULL || instance->state == NULL || module->state_bytes == 0) continue;
        if (near->count >= near->room.cap) return false;
        place(near, (evstep_watch){.state = instance->state, .bytes = module->state_bytes, .stale = false, .sum = 0});
    }
    return true;
}

static bool apart(const evstep_near *near) {
    for (uint32_t index = 1; index < near->count; index++) {
        const evstep_watch *before = &near->watches[index - 1u];
        if (before->state + before->bytes > near->watches[index].state) return false;
    }
    return true;
}

static void refresh(evstep_near *near, bool all) {
    for (uint32_t index = 0; index < near->count; index++) {
        evstep_watch *watch = &near->watches[index];
        if (!all && !watch->stale) continue;
        watch->sum = watch_sum(near, watch);
        watch->stale = false;
    }
}

void evstep_near_rescan(evstep_near *near) {
    if (near == NULL) return;
    refresh(near, true);
    near->broken = false;
}

void evstep_near_settle(evstep_near *near) {
    if (near == NULL || near->tracking) return;
    refresh(near, false);
    near->tracking = true;
}

void evstep_near_release(evstep_near *near) {
    if (near != NULL) near->tracking = false;
}

bool evstep_near_init(evstep_near *near, const evstep_near_room *room, const evplan *plan) {
    uint16_t systems;
    if (near == NULL || room == NULL || room->watches == NULL || plan == NULL) return false;
    *near = (evstep_near){.room = *room, .watches = room->watches, .count = 0, .broken = false, .tracking = false};
    systems = evplan_system_count(plan);
    for (uint16_t system = 0; system < systems; system++) {
        if (!take_system(near, plan, system)) return false;
    }
    if (!apart(near)) return false;
    evstep_near_rescan(near);
    return true;
}

bool evstep_near_holds(evstep_near *near) {
    if (near == NULL) return false;
    for (uint32_t index = 0; index < near->count && !near->broken; index++) {
        const evstep_watch *watch = &near->watches[index];
        if (!watch->stale && watch_sum(near, watch) != watch->sum) near->broken = true;
    }
    return !near->broken;
}

uint32_t evstep_near_find(const evstep_near *near, const unsigned char *base) {
    uint32_t low = 0;
    uint32_t high = near->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (near->watches[middle].state <= base) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    if (base == NULL || low == 0 || near->watches[low - 1u].state != base) return near->count;
    return low - 1u;
}
