#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void t_consolelock_sizes_and_codes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(consolelock_probe), 8u);
    CHECK_EQ_U64(test, sizeof(consolelock_locked), 16u);
    CHECK_EQ_U64(test, sizeof(consolelock_unlocked), 8u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_HELD, 1u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_PERM, 2u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_SYMLINK, 3u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_NOT_REGULAR, 4u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_WRONG_OWNER, 5u);
    CHECK_EQ_U64(test, CONSOLELOCK_REASON_IO, 6u);
}

static void t_consolelock_every_entry_is_external_consumed_no_tail(ctest_t *test) {
    evcat_report report;
    for (uint16_t idx = 0u; idx < consolelock_library.entry_count; idx++) {
        const ev_entry *entry = consolelock_library.entries[idx];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    }
}

CTEST_SUITE("consolelock_rows",
            {"consolelock_sizes_and_codes_pinned", t_consolelock_sizes_and_codes_pinned},
            {"consolelock_every_entry_is_external_consumed_no_tail",
             t_consolelock_every_entry_is_external_consumed_no_tail})
