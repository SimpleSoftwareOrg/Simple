#include <stdlib.h>
#include <string.h>

#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

enum { BYTES_STEPS = 12, BYTES_ROOM = 1200 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint16_t bytes_kinds[] = {SETS_ATTACHED, SETS_OK_GIVEN, SETS_OK_TAKEN_BACK, SETS_NOTE_SET, SETS_SIZE_WAIVED,
                                       PICTURES_FOREIGN_CALENDAR_EVENT_SET};
static const uint32_t bytes_fixed[] = {SETS_ATTACHED_BYTES, SETS_OK_GIVEN_BYTES, SETS_OK_TAKEN_BACK_BYTES, SETS_NOTE_SET_BYTES,
                                       SETS_SIZE_WAIVED_BYTES, sizeof(calendar_event_set)};

static void bytes_require(bool holds) {
    if (!holds) abort();
}

static size_t bytes_step(const uint8_t *data, size_t size) {
    static _Alignas(8) unsigned char payload[BYTES_ROOM];
    uint32_t kind = data[0] % 6u;
    uint32_t length = bytes_fixed[kind];
    if (kind == 1u || kind == 3u) length += (uint32_t)data[1] * 4u;
    size_t given = size - 2 < length ? size - 2 : length;
    memset(payload, data[1], sizeof payload);
    memcpy(payload, data + 2, given);
    bytes_require(picture_book_bench_fold(bytes_kinds[kind], payload, length));
    return given + 2;
}

static void bytes_check_set(const picture_book_book *book, const picture_book_set *set, uint32_t *notes) {
    if (set->subject_kind == 0) return;
    bytes_require(picture_book_find(book, set->subject_kind, set->subject) == set);
    for (uint32_t place = 0; place < PICTURE_BOOK_PLACES; place++) {
        bytes_require(set->places[place].size <= SETS_SIZE_COVER);
        bytes_require(set->places[place].given.number <= book->last_number);
    }
    if (set->note == 0) return;
    const picture_book_note *note = picture_book_note_of(book, set);
    bytes_require(note != NULL && note->held == 1 && note->text_bytes >= 1 && note->text_bytes <= SETS_NOTE_MAX);
    *notes += 1;
}

static void bytes_check(const picture_book_book *book) {
    uint32_t held = 0;
    uint32_t notes = 0;
    for (uint32_t set = 0; set < PICTURE_BOOK_SETS; set++) bytes_check_set(book, &book->sets[set], &notes);
    for (uint32_t note = 0; note < PICTURE_BOOK_NOTES; note++) held += book->notes[note].held;
    bytes_require(held == notes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t used = 0;
    picture_book_bench_open();
    for (uint32_t step = 0; step < BYTES_STEPS && size - used > 2; step++) used += bytes_step(data + used, size - used);
    bytes_check(picture_book_bench_book());
    return 0;
}
