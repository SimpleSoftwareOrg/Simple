#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { NUMBER = 77, SORT = 2, VERSION = 41, LINE = 1, EXPLORER = 2 };

static const uint64_t month_ms = 2592000000u;

static const itembook_cause cause = {.number = NUMBER, .project = 1, .kind = SORT};

static const itembook *g_book;

static void enter(uint64_t seq) {
    itembook_item item = itembook_kit_item(seq, 0);
    item.cause = cause.number;
    item.project = cause.project;
    item.cause_kind = cause.kind;
    item.version = VERSION;
    item.version_kind = LINE;
    (void)itembook_kit_enter(&item);
}

static void close_with(uint64_t seq, uint64_t time_ms, itembook_version version) {
    itembook_close fact = {.item = {.seq = seq}, .version = version, .time_ms = time_ms, .how = ITEMBOOK_DROPPED};
    (void)itembook_closed(g_book, &fact);
}

static bool closed_for(uint64_t number, uint8_t kind, uint64_t now_ms) {
    itembook_version version = {.number = number, .kind = kind};
    return itembook_closed_for(g_book, &cause, &version, now_ms);
}

static void t_closed_for_this_version_needs_the_same_kind_of_version(ctest_t *test) {
    itembook_known known;
    g_book = itembook_kit_begin(KIT_FEW);
    enter(1);
    close_with(1, KIT_TIME, (itembook_version){.number = VERSION, .kind = EXPLORER});
    CHECK(test, closed_for(VERSION, EXPLORER, KIT_TIME));
    CHECK(test, !closed_for(VERSION, LINE, KIT_TIME) && !closed_for(VERSION, 0, KIT_TIME));
    CHECK(test, !closed_for(VERSION + 1, EXPLORER, KIT_TIME) && !closed_for(VERSION - 1, EXPLORER, KIT_TIME));
    known = itembook_knows(g_book, &cause, KIT_TIME);
    CHECK_EQ_U64(test, known.version.number, VERSION);
    CHECK_EQ_U64(test, known.version.kind, EXPLORER);
    CHECK_EQ_U64(test, known.how, ITEMBOOK_DROPPED);
}

static void t_version_0_is_never_the_same(ctest_t *test) {
    g_book = itembook_kit_begin(KIT_FEW);
    CHECK(test, !closed_for(0, 0, KIT_TIME));
    enter(1);
    close_with(1, KIT_TIME, (itembook_version){.number = 0});
    CHECK_EQ_U64(test, itembook_knows(g_book, &cause, KIT_TIME).item.seq, 1);
    CHECK(test, !closed_for(0, 0, KIT_TIME) && !closed_for(VERSION, LINE, KIT_TIME));
}

static void t_an_open_item_is_closed_for_no_version(ctest_t *test) {
    g_book = itembook_kit_begin(KIT_FEW);
    enter(1);
    CHECK(test, !closed_for(VERSION, LINE, KIT_TIME));
    close_with(1, KIT_TIME, (itembook_version){.number = VERSION, .kind = LINE});
    CHECK(test, closed_for(VERSION, LINE, KIT_TIME));
    enter(2);
    CHECK(test, !closed_for(VERSION, LINE, KIT_TIME));
}

static void t_the_version_of_the_last_close_counts_for_30_days(ctest_t *test) {
    g_book = itembook_kit_begin(KIT_FEW);
    enter(1);
    close_with(1, KIT_TIME, (itembook_version){.number = VERSION, .kind = LINE});
    enter(2);
    close_with(2, KIT_TIME + 1, (itembook_version){.number = VERSION + 1, .kind = LINE});
    enter(3);
    close_with(3, KIT_TIME, (itembook_version){.number = VERSION + 2, .kind = LINE});
    CHECK(test, !closed_for(VERSION, LINE, KIT_TIME) && !closed_for(VERSION + 2, LINE, KIT_TIME));
    CHECK(test, closed_for(VERSION + 1, LINE, KIT_TIME + 1 + month_ms));
    CHECK(test, !closed_for(VERSION + 1, LINE, KIT_TIME + 2 + month_ms));
}

CTEST_SUITE("itembook_version",
            {"closed_for_this_version_needs_the_same_kind_of_version", t_closed_for_this_version_needs_the_same_kind_of_version},
            {"version_0_is_never_the_same", t_version_0_is_never_the_same},
            {"an_open_item_is_closed_for_no_version", t_an_open_item_is_closed_for_no_version},
            {"the_version_of_the_last_close_counts_for_30_days", t_the_version_of_the_last_close_counts_for_30_days})
