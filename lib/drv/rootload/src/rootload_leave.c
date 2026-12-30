#include <string.h>

#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/io/posix_own/posix_own.h"

typedef struct region {
    const void *start;
    size_t bytes;
    const char *name;
} region;

static bool holds(const region *part, const void *place) {
    return (uintptr_t)place - (uintptr_t)part->start < part->bytes;
}

static const char *room_part(const evseat_room *room, const void *place) {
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

static const char *page_part(const rootload_pages *rooms, uint8_t which, const void *place) {
    const region page = {rooms == NULL ? NULL : rooms[which].start, rooms == NULL ? 0 : rooms[which].bytes, "the room of the page"};
    return holds(&page, place) ? page.name : NULL;
}

const char *rootload_name_of(const rootload_next *next, const void *place) {
    const region loader = {next, sizeof *next, "the loader"};
    const char *name = holds(&loader, place) ? loader.name : rootswap_part(place);
    for (uint8_t which = 0; which < ROOTLOAD_ROOMS && name == NULL; which++) {
        name = room_part(&next->host->rooms[which], place);
        if (name == NULL) name = page_part(next->host->page_rooms, which, place);
    }
    return name == NULL ? "memory without a name" : name;
}

static bool given_back(const rootload_pages *rooms, uint8_t which) {
    return rooms == NULL || rooms[which].bytes == 0 || pown_give_back(rooms[which].start, rooms[which].bytes);
}

static void give_back(rootload_next *next, uint8_t which) {
    bool page_given = given_back(next->host->page_rooms, which);
    memset(&next->seats[which], 0, sizeof next->seats[which]);
    if (next->host->pages != NULL && given_back(next->host->pages, which) && page_given) next->used[which] = false;
}

static bool is_free_of(rootload_next *next, const pdl_file *file) {
    pdl_span span;
    pown_report report;
    pown_result result = POWN_FAILED;
    if (pdl_range(file, &span)) result = pown_search((pown_span){span.start, span.end}, &report);
    if (result == POWN_NOTHING) return true;
    if (next->left == ROOTLOAD_STUCK) return false;
    if (result == POWN_FAILED) rootload_tell_left(next->host->program, "could not be searched", 0);
    if (result == POWN_FOUND) rootload_tell_left(next->host->program, rootload_name_of(next, report.where), (uintptr_t)report.where);
    return false;
}

bool rootload_leave(rootload_next *next) {
    uint8_t which = rootload_other(next);
    rootload *file = &next->files[which];
    if (next->left == ROOTLOAD_ALONE) return true;
    file->exported = NULL;
    file->file.exported = NULL;
    give_back(next, which);
    if (is_free_of(next, &file->file) && rootload_close(file)) next->left = ROOTLOAD_ALONE;
    else next->left = ROOTLOAD_STUCK;
    return next->left == ROOTLOAD_ALONE;
}
