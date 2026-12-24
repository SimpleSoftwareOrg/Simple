#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void t_pageread_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(pageread_wanted), 72u);
    CHECK_EQ_U64(test, sizeof(pageread_done), 40u);
    CHECK_EQ_U64(test, offsetof(pageread_done, box_left), 24u);
    CHECK_EQ_U64(test, offsetof(pageread_done, box_height), 36u);
    CHECK_EQ_U64(test, PAGEREAD_UNMARKED, 13u);
    CHECK_EQ_U64(test, PAGEREAD_UNFOCUSED, 14u);
    CHECK_EQ_U64(test, PAGEREAD_FLAG_FOCUSED, 2u);
    CHECK_EQ_U64(test, PAGEREAD_FLAG_START_PAGE, 4u);
    CHECK_EQ_U64(test, sizeof(pageread_cancel), 8u);
    CHECK_EQ_U64(test, PAGEREAD_TAIL_MOST, 9104u);
    CHECK_EQ_U64(test, PAGEREAD_WANTED_MOST, 9176u);
    CHECK_EQ_U64(test, offsetof(pageread_wanted, frames_len), 30u);
    CHECK_EQ_U64(test, offsetof(pageread_wanted, at_y), 34u);
    CHECK_EQ_U64(test, offsetof(pageread_wanted, flags), 39u);
    CHECK_EQ_U64(test, offsetof(pageread_done, point_x), 12u);
    CHECK_EQ_U64(test, offsetof(pageread_done, point_y), 14u);
}

static void t_pageread_codes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, PAGEREAD_KIND_SCREEN, 1u);
    CHECK_EQ_U64(test, PAGEREAD_KIND_CHECKED, 5u);
    CHECK_EQ_U64(test, PAGEREAD_YES, 1u);
    CHECK_EQ_U64(test, PAGEREAD_NO, 2u);
    CHECK_EQ_U64(test, PAGEREAD_SIGN_IN, 3u);
    CHECK_EQ_U64(test, PAGEREAD_WRONG_ADDRESS, 5u);
    CHECK_EQ_U64(test, PAGEREAD_ABOVE, 8u);
    CHECK_EQ_U64(test, PAGEREAD_UNUSABLE, 10u);
    CHECK_EQ_U64(test, PAGEREAD_SILENT, 11u);
    CHECK_EQ_U64(test, PAGEREAD_BAD_REQUEST, 12u);
}

static void t_pageread_entries_hold(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, pageread_library.entry_count, 3u);
    for (uint16_t index = 0u; index < pageread_library.entry_count; index++) {
        const ev_entry *entry = pageread_library.entries[index];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

CTEST_SUITE("pageread_rows",
            {"pageread_sizes_pinned", t_pageread_sizes_pinned},
            {"pageread_codes_pinned", t_pageread_codes_pinned},
            {"pageread_entries_hold", t_pageread_entries_hold})
