#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/arena.h"
#include "lib/drv/rootsetup/rootclubpage.h"

bool root_page_room_fits(void *room, size_t given, size_t bytes, size_t align) {
    core_arena_t arena;
    return room != NULL && core_arena_init(&arena, room, given) && core_arena_alloc(&arena, bytes, align) == room;
}
