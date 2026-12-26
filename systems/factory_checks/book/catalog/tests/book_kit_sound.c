#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

typedef bool (*sound_fn)(const book_kit_record *record);

static ev_bytes tail_of(const book_kit_record *record) {
    uint32_t fixed = book_kit_layouts[record->entry].fixed_bytes;
    return (ev_bytes){.bytes = record->bytes + fixed, .len = record->length - fixed};
}

static bool known(const book_kit_record *record) {
    book_known event;
    memcpy(&event, record->bytes, sizeof event);
    return book_known_sound(&event, tail_of(record));
}

static bool counted(const book_kit_record *record) {
    book_counted event;
    memcpy(&event, record->bytes, sizeof event);
    return book_counted_sound(&event, tail_of(record));
}

static bool missed(const book_kit_record *record) {
    book_missed event;
    memcpy(&event, record->bytes, sizeof event);
    return book_missed_sound(&event);
}

static bool moved(const book_kit_record *record) {
    book_moved event;
    memcpy(&event, record->bytes, sizeof event);
    return book_moved_sound(&event);
}

static bool noisy(const book_kit_record *record) {
    book_noisy event;
    memcpy(&event, record->bytes, sizeof event);
    return book_noisy_sound(&event);
}

static bool stage_set(const book_kit_record *record) {
    book_stage_set event;
    memcpy(&event, record->bytes, sizeof event);
    return book_stage_set_sound(&event);
}

static bool corner(const book_kit_record *record) {
    book_corner event;
    memcpy(&event, record->bytes, sizeof event);
    return book_corner_sound(&event, tail_of(record));
}

static bool gone(const book_kit_record *record) {
    book_gone event;
    memcpy(&event, record->bytes, sizeof event);
    return book_gone_sound(&event, tail_of(record));
}

static bool handed(const book_kit_record *record) {
    book_handed event;
    memcpy(&event, record->bytes, sizeof event);
    return book_handed_sound(&event);
}

static bool part_taken(const book_kit_record *record) {
    book_part_taken event;
    memcpy(&event, record->bytes, sizeof event);
    return book_part_taken_sound(&event);
}

static bool list_answered(const book_kit_record *record) {
    book_list_answered event;
    memcpy(&event, record->bytes, sizeof event);
    return book_list_answered_sound(&event);
}

static bool looked(const book_kit_record *record) {
    book_looked event;
    memcpy(&event, record->bytes, sizeof event);
    return book_looked_sound(&event, tail_of(record));
}

bool book_kit_is_sound(const book_kit_record *record) {
    static const sound_fn sound[BOOK_KIT_ENTRIES] = {known,  counted, missed, moved,      noisy,         stage_set,
                                                     corner, gone,    handed, part_taken, list_answered, looked};
    return sound[record->entry](record);
}

bool book_kit_is_valid(const book_kit_record *record) {
    const ev_entry *entry = checks_book_catalog.entries[record->entry];
    if (evcat_layout(entry, record->bytes, record->length) != EVCAT_VALID) return false;
    return evcat_values(entry, record->bytes, record->length) == EVCAT_VALID;
}
