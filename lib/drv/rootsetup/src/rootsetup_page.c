#include <stdbool.h>
#include <stddef.h>

#include "lib/drv/rootsetup/rootclubpage.h"

static bool align_holds(size_t align) {
    return align != 0 && align <= ROOT_PAGE_ROOM_ALIGN && (align & (align - 1u)) == 0;
}

bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes) {
    if (seated == NULL || page == NULL) return false;
    *seated = *page;
    if (page->room_bytes == 0) return true;
    if (room == NULL || page->room_bytes > bytes || !align_holds(page->room_align)) return false;
    seated->asks.context = room;
    seated->presses.context = room;
    return true;
}
