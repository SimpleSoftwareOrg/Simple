#include <stdbool.h>
#include <stdint.h>

#include "apps/club/screens/closed/closed.h"
#include "ctest/ctest.h"

enum { SOURCES = 2, TOOLS_CLOSED = 13 };

static const char *const closed_reads_named[TOOLS_CLOSED] = {
    "cases.list", "inbox.list", "reservations.list", "people.list", "labour.report", "bank.wallet", "cash.count",
    "books.list", "invoices.list", "monthend.status", "feedback.list", "notifications.list", "shifts.list",
};

static const char *closed_why_of(const char *read) {
    return rows_closed_why(club_screens_sources.closed, club_screens_sources.closed_count, core_str_from_cstr(read));
}

static void t_every_source_with_columns_is_allowed(ctest_t *test) {
    uint32_t place = 0;
    CHECK_EQ_U64(test, club_screens_sources.source_count, SOURCES);
    CHECK_EQ_U64(test, rows_sources_check(&club_screens_sources, &place), ROWS_SOURCES_SOUND);
}

static void t_each_closed_read_is_refused_with_a_sentence(ctest_t *test) {
    for (uint32_t index = 0; index < TOOLS_CLOSED; index++) CHECK(test, closed_why_of(closed_reads_named[index]) != NULL);
    CHECK(test, closed_why_of("shifts.mine") == NULL);
    CHECK(test, closed_why_of("calendar.upcoming") == NULL);
}

static void t_a_closed_read_with_columns_is_a_fault(ctest_t *test) {
    rows_sources all = club_screens_sources;
    for (uint32_t index = 0; index < TOOLS_CLOSED; index++) {
        rows_source source = {.read = closed_reads_named[index], .table = club_screens_sources.sources[0].table};
        uint32_t place = SOURCES;
        all.sources = &source;
        all.source_count = 1;
        CHECK_EQ_U64(test, rows_sources_check(&all, &place), ROWS_SOURCES_SOURCE);
    }
}

CTEST_SUITE("closed", {"every_source_with_columns_is_allowed", t_every_source_with_columns_is_allowed},
            {"each_closed_read_is_refused_with_a_sentence", t_each_closed_read_is_refused_with_a_sentence},
            {"a_closed_read_with_columns_is_a_fault", t_a_closed_read_with_columns_is_a_fault})
