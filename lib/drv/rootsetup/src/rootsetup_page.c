#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootclubpage.h"

static bool stands_right(const void *room, size_t align) {
    if (align == 0 || align > ROOT_PAGE_ROOM_ALIGN || (align & (align - 1u)) != 0) return false;
    return room != NULL && (uintptr_t)room % align == 0;
}

bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes) {
    if (seated == NULL || page == NULL) return false;
    *seated = *page;
    if (page->room_bytes == 0) return true;
    if (page->room_bytes > bytes || !stands_right(room, page->room_align)) return false;
    seated->asks.context = room;
    seated->presses.context = room;
    return true;
}
