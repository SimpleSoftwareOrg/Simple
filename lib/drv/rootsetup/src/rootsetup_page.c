#include <stdbool.h>
#include <stddef.h>

#include "lib/drv/rootsetup/rootclubpage.h"

static bool align_holds(size_t align) {
    return align != 0 && align <= ROOT_PAGE_ROOM_ALIGN && (align & (align - 1u)) == 0;
}

bool root_page_room_fits(void *room, size_t given, size_t bytes, size_t align) {
    return room != NULL && bytes <= given && align_holds(align) && __builtin_is_aligned(room, align);
}

static bool alone_fits(const root_club_page *page) {
    if (page->room_bytes == 0) return true;
    if (page->presses.ops != NULL && page->presses.ops->begin != NULL && page->presses.context != page->asks.context) return false;
    return root_page_room_fits(page->asks.context, page->room_given, page->room_bytes, page->room_align);
}

bool root_club_page_fits(const root_club_page *page) {
    return alone_fits(page) && (page->switched == NULL || alone_fits(page->switched));
}

bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes) {
    if (seated == NULL || page == NULL) return false;
    *seated = *page;
    if (page->room_bytes == 0) return true;
    if (!root_page_room_fits(room, bytes, page->room_bytes, page->room_align)) return false;
    seated->asks.context = room;
    seated->presses.context = room;
    seated->room_given = bytes;
    return true;
}
