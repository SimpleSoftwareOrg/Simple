#include <string.h>

#include "systems/pictures/shared/nights/src/nights_internal.h"

typedef enum room_group { ROOM_BARE = 1, ROOM_OVER = 2, ROOM_DATED = 3 } room_group;

static bool room_in(const nights_night *night, room_group group, int64_t now_s) {
    bool dated = (night->parts & NIGHTS_HAS_CORE) != 0;
    if (group == ROOM_BARE) return night->parts != 0 && !dated;
    if (group == ROOM_OVER) return dated && night->end_s <= now_s;
    return dated;
}

static bool room_before(const nights_night *left, const nights_night *right, room_group group) {
    if (group == ROOM_BARE) return left->order < right->order;
    if (left->end_s != right->end_s) return left->end_s < right->end_s;
    return memcmp(left->event_id, right->event_id, NIGHTS_ID_BYTES) < 0;
}

static nights_night *room_first(nights_book *book, room_group group) {
    int64_t now_s = nights_seconds(book->newest_us);
    nights_night *first = NULL;
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        nights_night *night = &book->nights[index];
        if (!room_in(night, group, now_s)) continue;
        if (first == NULL || room_before(night, first, group)) first = night;
    }
    return first;
}

static nights_night *room_empty(nights_book *book) {
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        if (book->nights[index].parts == 0) return &book->nights[index];
    }
    return NULL;
}

static nights_night *room_for_part(nights_book *book) {
    nights_night *bare = room_first(book, ROOM_BARE);
    if (bare != NULL) return bare;
    return room_first(book, book->tick_us == 0 ? ROOM_DATED : ROOM_OVER);
}

static nights_night *room_for_night(nights_book *book, int64_t end_s) {
    if (book->tick_us == 0) {
        nights_night *bare = room_first(book, ROOM_BARE);
        if (bare != NULL) return bare;
        nights_night *first = room_first(book, ROOM_DATED);
        return first != NULL && first->end_s < end_s ? first : NULL;
    }
    nights_night *over = room_first(book, ROOM_OVER);
    if (over != NULL && (end_s > nights_seconds(book->newest_us) || end_s >= over->end_s)) return over;
    return room_first(book, ROOM_BARE);
}

static void room_refused(nights_book *book, const nights_arrival *arrival) {
    if (arrival->part != NIGHTS_HAS_CORE) {
        nights_count(&book->parts_dropped);
        nights_lost_remember(book, arrival->event_id, arrival->part);
        return;
    }
    if (book->tick_us == 0 || arrival->end_s > nights_seconds(book->newest_us)) nights_count(&book->not_held);
}

static void room_leave(nights_book *book, const nights_night *night) {
    if (night->parts == 0) return;
    uint8_t lost = (night->parts & (UINT8_MAX ^ NIGHTS_HAS_CORE)) | night->missing;
    if (night->oks[0].held != 0) lost |= NIGHTS_HAS_OKS;
    nights_lost_remember(book, night->event_id, lost);
    if ((night->parts & NIGHTS_HAS_CORE) == 0) nights_count(&book->parts_dropped);
    else if (night->end_s > nights_seconds(book->newest_us)) nights_count(&book->displaced);
}

nights_night *nights_held(nights_book *book, const uint8_t *event_id) {
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        nights_night *night = &book->nights[index];
        if (night->parts != 0 && memcmp(night->event_id, event_id, NIGHTS_ID_BYTES) == 0) return night;
    }
    return NULL;
}

static nights_night *room_choose(nights_book *book, const nights_arrival *arrival) {
    nights_night *empty = room_empty(book);
    if (empty != NULL) return empty;
    if (arrival->part == NIGHTS_HAS_CORE) return room_for_night(book, arrival->end_s);
    return room_for_part(book);
}

static void room_enter(nights_book *book, nights_night *night, const uint8_t *event_id) {
    uint8_t missing = nights_lost_take(book, event_id);
    room_leave(book, night);
    memset(night, 0, sizeof *night);
    memcpy(night->event_id, event_id, NIGHTS_ID_BYTES);
    nights_count(&book->next_order);
    night->order = book->next_order;
    night->missing = missing;
    if (missing != 0) nights_count(&book->came_back);
}

nights_night *nights_claim(nights_book *book, const nights_arrival *arrival) {
    nights_night *night = nights_held(book, arrival->event_id);
    if (night == NULL) {
        night = room_choose(book, arrival);
        if (night == NULL) {
            room_refused(book, arrival);
            return NULL;
        }
        room_enter(book, night, arrival->event_id);
    }
    night->parts |= arrival->part;
    night->missing = night->missing & (UINT8_MAX ^ arrival->part);
    return night;
}

nights_night *nights_part(nights_book *book, const uint8_t *event_id, uint8_t part) {
    nights_arrival arrival = {.event_id = event_id, .part = part};
    return nights_claim(book, &arrival);
}

void nights_book_on_tick(nights_book *book, const ev_head *head, const clock_tick *event) {
    (void)event;
    if (head->time_us <= 0) return;
    nights_see(book, head->time_us);
    book->tick_us = head->time_us;
}
