#include <string.h>

#include "lib/base/core/units.h"
#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

static const int64_t looks_keep_us = (int64_t)PICTURE_BOOK_KEEP_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

static bool looks_ok_stands(const picture_book_place *place) {
    return place->given.number != 0 && picture_book_same_hash(place->given.hash, place->current.hash);
}

static bool looks_changed(const picture_book_place *place, const picture_book_asked *asked) {
    if (looks_ok_stands(place) && !picture_book_same_hash(place->given.facts, asked->facts)) return true;
    if (place->current.source != SETS_SOURCE_MADE || !picture_book_filled(asked->inputs, SETS_HASH_BYTES)) return false;
    return !picture_book_same_hash(place->current.inputs, asked->inputs);
}

picture_book_look picture_book_picture_state(const picture_book_place *place, bool note, const picture_book_asked *asked) {
    if (asked->making != 0) return PICTURE_BOOK_MAKING;
    if (asked->problem != 0 || note) return PICTURE_BOOK_PROBLEM;
    if (place == NULL || place->current.bytes == 0) return PICTURE_BOOK_NONE;
    if (looks_changed(place, asked)) return PICTURE_BOOK_CHANGED;
    return looks_ok_stands(place) ? PICTURE_BOOK_OK : PICTURE_BOOK_NEW;
}

picture_book_look picture_book_set_state(const picture_book_set *set, const picture_book_wanted *wanted) {
    picture_book_look worst = PICTURE_BOOK_OK;
    uint32_t counted = 0;
    for (uint32_t index = 0; index < wanted->count; index++) {
        const picture_book_place *place = picture_book_place_of(set, wanted->sizes[index]);
        if (place != NULL && place->waived != 0) continue;
        picture_book_look look = picture_book_picture_state(place, set != NULL && set->note != 0, &wanted->asked[index]);
        if (look > worst) worst = look;
        counted++;
    }
    return counted == 0 ? PICTURE_BOOK_NONE : worst;
}

picture_book_answer picture_book_may_ok(const picture_book_set *set, const sets_ok_record *record, const uint8_t *facts) {
    if (!picture_book_record_valid(record)) return (picture_book_answer){.verdict = PICTURE_BOOK_BAD_RECORD};
    for (uint32_t index = 0; index < record->size_count; index++) {
        const picture_book_place *place = picture_book_place_of(set, record->sizes[index]);
        const uint8_t *hash = record->hashes + (size_t)index * SETS_HASH_BYTES;
        if (place == NULL || place->current.bytes == 0 || !picture_book_same_hash(place->current.hash, hash)) {
            return (picture_book_answer){.verdict = PICTURE_BOOK_OTHER_PICTURE, .size = record->sizes[index]};
        }
    }
    bool same = picture_book_same_hash(record->facts, facts);
    return (picture_book_answer){.verdict = same ? PICTURE_BOOK_MAY_OK : PICTURE_BOOK_FACTS_CHANGED};
}

static bool looks_names(const picture_book_place *place, const uint8_t *hash) {
    return picture_book_same_hash(place->current.hash, hash) || picture_book_same_hash(place->current.small, hash) ||
           picture_book_same_hash(place->given.hash, hash) || picture_book_same_hash(place->given_before.hash, hash);
}

static bool looks_named_earlier(const picture_book_place *place, const uint8_t *hash) {
    return picture_book_same_hash(place->earlier.hash, hash) || picture_book_same_hash(place->earlier.small, hash);
}

static bool looks_still_kept(const picture_book_place *place, int64_t now_us) {
    int64_t left_us = place->earlier.left_us;
    return left_us > INT64_MAX - looks_keep_us || now_us < left_us + looks_keep_us;
}

static bool looks_holds(const picture_book_place *place, const uint8_t *hash, const int64_t *now_us) {
    if (place->size == 0) return false;
    if (looks_names(place, hash)) return true;
    return looks_named_earlier(place, hash) && (now_us == NULL || looks_still_kept(place, *now_us));
}

static bool looks_search(const picture_book_book *book, const uint8_t *hash, const int64_t *now_us) {
    if (!picture_book_filled(hash, SETS_HASH_BYTES)) return false;
    for (uint32_t set = 0; set < PICTURE_BOOK_SETS; set++) {
        for (uint32_t place = 0; place < PICTURE_BOOK_PLACES; place++) {
            if (looks_holds(&book->sets[set].places[place], hash, now_us)) return true;
        }
    }
    return false;
}

bool picture_book_knows(const picture_book_book *book, const uint8_t *hash) {
    return looks_search(book, hash, NULL);
}

bool picture_book_wants(const picture_book_book *book, const uint8_t *hash, int64_t now_us) {
    return looks_search(book, hash, &now_us);
}
