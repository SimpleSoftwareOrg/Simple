#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootclubpage.h"

static bool align_holds(size_t align, const void *room) {
    uintptr_t place = 0;
    memcpy(&place, &room, sizeof place);
    return align != 0 && align <= ROOT_PAGE_ROOM_ALIGN && (align & (align - 1u)) == 0 && place % align == 0;
}

bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes) {
    if (seated == NULL || page == NULL) return false;
    *seated = *page;
    if (page->room_bytes == 0) return true;
    if (room == NULL || page->room_bytes > bytes || !align_holds(page->room_align, room)) return false;
    seated->asks.context = room;
    seated->presses.context = room;
    return true;
}
