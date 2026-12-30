#include <string.h>

#include "lib/drv/rootload/src/rootload_internal.h"

typedef struct region {
    const void *start;
    size_t bytes;
    const char *name;
} region;

static bool holds(const region *part, uintptr_t place) {
    return pown_holds(part->start, part->bytes, place);
}

static const char *room_part(const evseat_room *room, uintptr_t place) {
    const region parts[] = {{room->states, room->state_bytes, "the states"},
                            {room->tables, room->table_bytes, "the tables"},
                            {room->memory.bytes, room->memory.size, "the memory of the event host"},
                            {room->scratch, room->scratch_bytes, "the scratch memory"},
                            {room->plan.kinds, room->plan.kind_cap * sizeof *room->plan.kinds, "the plan"},
                            {room->plan.refs, room->plan.ref_cap * sizeof *room->plan.refs, "the plan"},
                            {room->plan.instances, room->plan.instance_cap * sizeof *room->plan.instances, "the plan"}};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (holds(&parts[index], place)) return parts[index].name;
    }
    return NULL;
}

static const char *page_part(const rootload_pages *rooms, uint8_t which, uintptr_t place) {
    const region page = {rooms == NULL ? NULL : rooms[which].start, rooms == NULL ? 0 : rooms[which].bytes, "the room of the page"};
    return holds(&page, place) ? page.name : NULL;
}

const char *rootload_name_of(const rootload_next *next, uintptr_t place) {
    const region loader = {next, sizeof *next, "the loader"};
    const char *name = holds(&loader, place) ? loader.name : rootswap_part(place);
    for (uint8_t which = 0; which < ROOTLOAD_ROOMS && name == NULL; which++) {
        name = room_part(&next->host->rooms[which], place);
        if (name == NULL) name = page_part(next->host->page_rooms, which, place);
    }
    return name == NULL ? "memory without a name" : name;
}

static rootload_trace trace_of(const rootload_next *next) {
    const pown_search *search = &next->search;
    const rootload_pages *rooms = next->host->pages;
    rootload_trace trace = {.name = rootload_name_of(next, search->where), .place = search->where, .room = ROOTLOAD_ROOMS};
    trace.into = search->found - search->file.start;
    for (uint8_t which = 0; rooms != NULL && which < ROOTLOAD_ROOMS; which++) {
        if (!pown_holds(rooms[which].start, rooms[which].bytes, search->where)) continue;
        trace.room = which;
        trace.place = search->where - pown_address(rooms[which].start);
    }
    return trace;
}

static bool given_back(const rootload_pages *rooms, uint8_t which) {
    return rooms == NULL || rooms[which].bytes == 0 || pown_give_back(rooms[which].start, rooms[which].bytes);
}

static void give_back(rootload_next *next, uint8_t which) {
    bool page_given = given_back(next->host->page_rooms, which);
    memset(&next->seats[which], 0, sizeof next->seats[which]);
    if (next->host->pages != NULL && given_back(next->host->pages, which) && page_given) next->used[which] = false;
}

static const char UNSEARCHED[] = "the memory of the program could not be searched";
static const char UNOPENED[] = "the program did not open its memory before it closed it to others";
const char rootload_maps_full[] = "the list of mapped memory ranges is close to its limit; start the program again";

static bool begin_search(rootload_next *next, const pdl_file *file) {
    pdl_span span;
    pdl_parts parts;
    pown_search *search = &next->search;
    if (!pdl_range(file, &span) || !pdl_parts_of(file, &parts)) return false;
    search->file = (pown_span){span.start, span.end};
    for (uint32_t index = 0; index < parts.count; index++) search->parts[index] = (pown_span){parts.spans[index].start, parts.spans[index].end};
    search->part_count = parts.count;
    return pown_begin(search) == POWN_GOING;
}

static bool begin_leave(rootload_next *next, uint8_t which) {
    rootload *file = &next->files[which];
    file->exported = NULL;
    file->file.exported = NULL;
    give_back(next, which);
    return begin_search(next, &file->file);
}

static rootload_left stay(rootload_next *next, pown_result result) {
    const rootload_trace trace = trace_of(next);
    const char *why = next->search.maps_full ? rootload_maps_full : (pown_opened() ? UNSEARCHED : UNOPENED);
    if (result == POWN_FOUND) rootload_tell_left(next->host->program, &trace);
    else rootload_tell_refusal(next->host->program, core_str_from_cstr("the application file before stays loaded: "), why);
    return ROOTLOAD_STUCK;
}

rootload_left rootload_leave(rootload_next *next) {
    uint8_t which = rootload_other(next);
    pown_result result = POWN_GOING;
    if (next->left == ROOTLOAD_LEAVING) {
        next->left = begin_leave(next, which) ? ROOTLOAD_SEARCHED : stay(next, POWN_FAILED);
        return next->left;
    }
    if (next->left != ROOTLOAD_SEARCHED) return next->left;
    result = pown_turn(&next->search);
    if (result == POWN_GOING) return ROOTLOAD_SEARCHED;
    next->left = result == POWN_NOTHING && rootload_close(&next->files[which]) ? ROOTLOAD_ALONE : stay(next, result);
    return next->left;
}

bool rootload_leave_now(rootload_next *next) {
    rootload_left left;
    if (next->left == ROOTLOAD_STUCK) next->left = ROOTLOAD_LEAVING;
    left = rootload_leave(next);
    while (left == ROOTLOAD_SEARCHED) left = rootload_leave(next);
    return left == ROOTLOAD_ALONE;
}
