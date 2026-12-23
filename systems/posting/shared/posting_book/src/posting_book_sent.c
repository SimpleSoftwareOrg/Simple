#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum { SENT_OPENING_MAX = 64 };

_Static_assert(SHA256_BYTES == POSTING_BOOK_HASH_BYTES, "a row keeps whole hashes");

static void fill_text(posting_book_sent *sent, const posting_book_post *post) {
    uint8_t opening = 0;
    if (post->text_bytes > POSTING_BOOK_TEXT_MAX || !sha256_of(post->text, post->text_bytes, sent->text_hash)) return;
    while (opening < SENT_OPENING_MAX && opening < post->text_bytes) opening++;
    if (!sha256_of(post->text, opening, sent->opening_hash)) return;
    sent->opening_bytes = opening;
    sent->known |= POSTING_BOOK_SENT_TEXT;
}

static void fill_place(posting_book_sent *sent, const posting_book_words *words) {
    const posting_route_ids *place = words->place;
    memset(&sent->place, 0, sizeof sent->place);
    sent->place.present = place->present;
    sent->place.channel = place->channel;
    sent->place.is_test = words->is_test;
    sent->place.route_id = place->route_id;
    for (uint32_t index = 0; index < place->count && index < POSTING_ROUTE_IDS; index++) {
        if (place->items[index].kind == 0 || place->items[index].kind > POSTING_ROUTE_PLACE_KINDS) continue;
        sent->place.items[sent->place.count] = place->items[index];
        sent->place.count += 1u;
    }
    sent->known |= POSTING_BOOK_SENT_PLACE;
}

static bool wants(const posting_book_sent *sent, uint8_t part) {
    return (sent->known & part) == 0;
}

static void fill_start(posting_book_sent *sent, const posting_book_words *words) {
    if (words->has_start == 0 || !wants(sent, POSTING_BOOK_SENT_START)) return;
    sent->start_utc = words->post->event_start_utc;
    sent->known |= POSTING_BOOK_SENT_START;
}

static void fill_title(posting_book_sent *sent, const posting_book_words *words) {
    if (words->has_title == 0 || !wants(sent, POSTING_BOOK_SENT_TITLE)) return;
    if (sha256_of(words->title, words->title_bytes, sent->title_hash)) sent->known |= POSTING_BOOK_SENT_TITLE;
}

void posting_book_fill_sent(posting_book_sent *sent, const posting_book_words *words) {
    if (words->place != NULL && wants(sent, POSTING_BOOK_SENT_PLACE)) fill_place(sent, words);
    if (words->post == NULL) return;
    fill_start(sent, words);
    fill_title(sent, words);
    if (wants(sent, POSTING_BOOK_SENT_TEXT)) fill_text(sent, words->post);
}
