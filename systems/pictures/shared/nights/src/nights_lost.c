#include <string.h>

#include "lib/base/core/units.h"
#include "systems/pictures/shared/nights/src/nights_internal.h"

enum { LOST_LEAP_DAYS = 366 };

static const int64_t lost_leap_us = (int64_t)LOST_LEAP_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

int64_t nights_seconds(int64_t time_us) {
    return time_us / CORE_MICROS_PER_SECOND;
}

static bool lost_leaps(const nights_book *book, int64_t time_us) {
    return book->newest_us >= lost_leap_us && time_us - book->newest_us > lost_leap_us;
}

void nights_see(nights_book *book, int64_t time_us) {
    if (time_us <= book->newest_us) return;
    if (lost_leaps(book, time_us)) {
        if (book->leap_us == time_us) return;
        if (book->leap_us == 0) {
            book->leap_us = time_us;
            return;
        }
        if (book->leap_us < time_us) time_us = book->leap_us;
    }
    book->newest_us = time_us;
    book->leap_us = 0;
}

static nights_lost *lost_of(nights_book *book, const uint8_t *event_id) {
    for (uint32_t index = 0; index < NIGHTS_LOST; index++) {
        nights_lost *lost = &book->lost[index];
        if (lost->parts != 0 && memcmp(lost->event_id, event_id, NIGHTS_ID_BYTES) == 0) return lost;
    }
    return NULL;
}

void nights_lost_remember(nights_book *book, const uint8_t *event_id, uint8_t parts) {
    if (parts == 0) return;
    nights_lost *lost = lost_of(book, event_id);
    if (lost == NULL) {
        lost = &book->lost[book->lost_next % NIGHTS_LOST];
        book->lost_next = (book->lost_next + 1) % NIGHTS_LOST;
        memset(lost, 0, sizeof *lost);
        memcpy(lost->event_id, event_id, NIGHTS_ID_BYTES);
    }
    lost->parts |= parts;
}

void nights_lost_forget(nights_book *book, const uint8_t *event_id) {
    nights_lost *lost = lost_of(book, event_id);
    if (lost != NULL) memset(lost, 0, sizeof *lost);
}

uint8_t nights_lost_take(nights_book *book, const uint8_t *event_id) {
    nights_lost *lost = lost_of(book, event_id);
    if (lost == NULL) return 0;
    uint8_t parts = lost->parts;
    memset(lost, 0, sizeof *lost);
    return parts;
}
