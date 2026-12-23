#include <stdbool.h>
#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"

static size_t place_bytes(const char *number, size_t bytes) {
    size_t place = bytes;
    while (place > 0 && number[place - 1u] != '/' && number[place - 1u] != ':') place -= 1u;
    return place;
}

static bool is_same_message(const posting_book_pub *pub, const posting_book_seen *seen) {
    const char *number = seen->number;
    const size_t old_place = place_bytes(pub->remote_id, pub->remote_id_bytes);
    const size_t new_place = place_bytes(number, seen->number_bytes);
    const size_t length = pub->remote_id_bytes - old_place;
    if (old_place > 0 && new_place > 0) {
        return seen->number_bytes == pub->remote_id_bytes && memcmp(number, pub->remote_id, pub->remote_id_bytes) == 0;
    }
    return seen->number_bytes - new_place == length && memcmp(number + new_place, pub->remote_id + old_place, length) == 0;
}

static bool is_other_message(const posting_book_pub *pub, const posting_book_seen *seen) {
    if (seen->is_look == 0 || pub->state != POSTING_BOOK_PUB_LIVE || pub->remote_id_bytes == 0) return false;
    return seen->number_bytes != 0 && !is_same_message(pub, seen);
}

static bool is_change(const posting_book_pub *pub) {
    return pub->due_utc == 0;
}

static void take_number(posting_book_pub *pub, const posting_book_seen *seen) {
    const bool is_known = pub->state == POSTING_BOOK_PUB_LIVE && pub->remote_id_bytes != 0;
    if (seen->number_bytes == 0 || seen->number == NULL) return;
    if (seen->is_look == 0) {
        pub->is_match = 0;
        pub->is_refused = 0;
    }
    if (seen->is_look != 0 && !is_known && !is_change(pub)) {
        pub->is_match = pub->is_sent_number != 0 ? 0u : 1u;
        pub->was_match |= pub->is_match;
    }
    posting_book_set_number(pub, seen->number, seen->number_bytes);
}

void posting_book_take_live(posting_book_pub *pub, const posting_book_seen *seen) {
    if (!is_other_message(pub, seen)) take_number(pub, seen);
    pub->state = POSTING_BOOK_PUB_LIVE;
    if (seen->is_look != 0 && seen->is_confirmed != 0 && pub->is_refused == 0) pub->is_closed = 0;
}
