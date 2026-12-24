#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/line/catalog/line_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct entry_expect {
    const char *name;
    uint32_t fixed;
    uint32_t most;
} entry_expect;

static const entry_expect wanted[] = {
    {"line.opened", 8, 8},  {"line.in", 16, 16 + 16384}, {"line.out", 16, 16 + 16384},
    {"line.closed", 8, 8}, {"line.taken", 16, 16},      {"line.refused", 16, 16},
};

static void t_every_entry_is_external_and_consumed(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, line_library.entry_count, sizeof wanted / sizeof wanted[0]);
    for (uint16_t index = 0; index < line_library.entry_count; index++) {
        const ev_entry *entry = line_library.entries[index];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_STR(test, entry->name, wanted[index].name);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, wanted[index].fixed);
        CHECK_EQ_U64(test, evcat_payload_max(entry), wanted[index].most);
    }
}

static void t_reasons_and_limits_keep_their_values(ctest_t *test) {
    CHECK_EQ_I64(test, LINE_CLOSED_GONE, 1);
    CHECK_EQ_I64(test, LINE_CLOSED_STALLED, 2);
    CHECK_EQ_I64(test, LINE_CLOSED_TOO_LONG, 3);
    CHECK_EQ_I64(test, LINE_CLOSED_NOT_UNDERSTOOD, 4);
    CHECK_EQ_I64(test, LINE_CLOSED_COUNT, 5);
    CHECK_EQ_I64(test, LINE_CLOSED_REPLACED, 6);
    CHECK_EQ_I64(test, LINE_REFUSED_FULL, 1);
    CHECK_EQ_I64(test, LINE_REFUSED_NUMBER, 2);
    CHECK_EQ_I64(test, LINE_CONNECTIONS, 4);
    CHECK_EQ_I64(test, LINE_WAITING_MOST, 256);
}

CTEST_SUITE("line_rows",
            {"every_entry_is_external_and_consumed", t_every_entry_is_external_and_consumed},
            {"reasons_and_limits_keep_their_values", t_reasons_and_limits_keep_their_values})
