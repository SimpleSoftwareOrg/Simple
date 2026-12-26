#include "systems/factory_checks/book/catalog/checks_book_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"

static const ev_entry *const checks_book_entries[] = {
    &book_known_entry,
    &book_counted_entry,
    &book_missed_entry,
    &book_moved_entry,
    &book_noisy_entry,
    &book_stage_set_entry,
    &book_corner_entry,
    &book_gone_entry,
    &book_handed_entry,
    &book_part_taken_entry,
    &book_list_answered_entry,
    &book_looked_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog *const checks_book_libraries[] = {
    &clock_library,
};

const ev_catalog checks_book_catalog = {
    .name = "checks.book",
    .scope = CHECKS_BOOK_SCOPE,
    .entries = checks_book_entries,
    .entry_count = sizeof checks_book_entries / sizeof checks_book_entries[0],
    .libraries = checks_book_libraries,
    .library_count = sizeof checks_book_libraries / sizeof checks_book_libraries[0],
};
