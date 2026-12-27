#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

static const row_expect opened_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"slot", EV_U8, EV_PLAIN, 8, 1, true, 0, UI_SLOT_LAST},
    {"reserved", EV_U8, EV_RESERVED, 9, UI_OPENED_RESERVED_BYTES, false, 0, 0},
};

static const row_expect action_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"bytes", EV_U32, EV_TAIL_PART, 8, 1, true, 1, UI_LINE_MAX},
    {"reserved", EV_U32, EV_RESERVED, 12, 1, false, 0, 0},
};

static const row_expect closed_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"sent", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"drop_bytes", EV_U32, EV_PLAIN, 16, 1, true, 0, UI_DROP_MAX},
    {"reason", EV_U8, EV_PLAIN, 20, 1, true, UI_CLOSED_PEER_GONE, UI_CLOSED_OTHER_SIGNIN},
    {"skipped", EV_U8, EV_PLAIN, 21, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 22, UI_CLOSED_RESERVED_BYTES, false, 0, 0},
};

static const row_expect viewer_rows[] = {
    {"conn", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"session", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"slot", EV_U8, EV_PLAIN, 16, 1, true, 0, 15},
    {"way", EV_U8, EV_PLAIN, 17, 1, true, 1, 2},
    {"how", EV_U8, EV_PLAIN, 18, 1, true, 1, 3},
    {"spare_byte", EV_U8, EV_PLAIN, 19, 1, true, 0, 0},
    {"spare_word", EV_U32, EV_PLAIN, 20, 1, true, 0, 0},
};

static void expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void expect_rows(ctest_t *test, const ev_entry *entry, const row_expect *want, size_t want_count) {
    CHECK_EQ_U64(test, entry->field_count, want_count);
    for (size_t index = 0; index < want_count && index < entry->field_count; index++) {
        expect_row(test, &entry->fields[index], &want[index]);
    }
}

static void expect_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
    CHECK(test, entry->tail_fields == NULL);
}

static void t_opened_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &ui_opened_entry, opened_rows, sizeof opened_rows / sizeof opened_rows[0]);
}

static void t_action_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &ui_action_entry, action_rows, sizeof action_rows / sizeof action_rows[0]);
}

static void t_closed_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &ui_closed_entry, closed_rows, sizeof closed_rows / sizeof closed_rows[0]);
}

static void t_viewer_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &ui_viewer_entry, viewer_rows, sizeof viewer_rows / sizeof viewer_rows[0]);
}

static void t_entries_carry_their_fixed_size_border_and_use(ctest_t *test) {
    expect_entry(test, &ui_opened_entry, "ui.opened", sizeof(ui_opened));
    expect_entry(test, &ui_action_entry, "ui.action", sizeof(ui_action));
    expect_entry(test, &ui_closed_entry, "ui.closed", sizeof(ui_closed));
    expect_entry(test, &ui_viewer_entry, "ui.viewer", sizeof(ui_viewer));
}

static void t_only_action_has_a_tail(ctest_t *test) {
    CHECK_EQ_I64(test, ui_opened_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, ui_action_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, ui_closed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, ui_viewer_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, ui_opened_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, ui_action_entry.tail_max_bytes, UI_LINE_MAX);
    CHECK_EQ_U64(test, ui_closed_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, ui_viewer_entry.tail_max_bytes, 0);
}

static void t_payload_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&ui_opened_entry), 16);
    CHECK_EQ_U64(test, evcat_payload_max(&ui_action_entry), 16 + 16384);
    CHECK_EQ_U64(test, evcat_payload_max(&ui_closed_entry), 24);
    CHECK_EQ_U64(test, evcat_payload_max(&ui_viewer_entry), 24);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&ui_opened_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&ui_action_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&ui_closed_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&ui_viewer_entry, &report), EVCAT_OK);
}

static void t_close_reasons_keep_their_values(ctest_t *test) {
    const int64_t reasons[] = {UI_CLOSED_PEER_GONE,     UI_CLOSED_SEND_FAILED, UI_CLOSED_LINE_TOO_LONG,
                               UI_CLOSED_STALLED_WRITE, UI_CLOSED_SERVER_STOP, UI_CLOSED_UNKNOWN,
                               UI_CLOSED_BAD_FRAME,     UI_CLOSED_RENDER_OVERFLOW, UI_CLOSED_STALE_TIMEOUT,
                               UI_CLOSED_SIGNIN_ENDED,  UI_CLOSED_NEWER_PAGE, UI_CLOSED_SAME_PAGE,
                               UI_CLOSED_OTHER_SIGNIN};
    int64_t want = 1;
    for (size_t index = 0; index < sizeof reasons / sizeof reasons[0]; index++) {
        CHECK_EQ_I64(test, reasons[index], want);
        want++;
    }
    CHECK_EQ_I64(test, want, 14);
    CHECK_EQ_U64(test, UI_MAX_CONN, 4);
}

static void t_viewer_words_keep_their_values(ctest_t *test) {
    CHECK_EQ_I64(test, UI_WAY_LOCAL, 1);
    CHECK_EQ_I64(test, UI_WAY_BROWSER, 2);
    CHECK_EQ_I64(test, UI_HOW_SETTINGS, 1);
    CHECK_EQ_I64(test, UI_HOW_OUTSIDE, 2);
    CHECK_EQ_I64(test, UI_HOW_SESSION, 3);
    CHECK_EQ_I64(test, UI_WAY_SHIFT, 29);
}

CTEST_SUITE("ui_rows",
            {"opened_rows_equal_the_struct", t_opened_rows_equal_the_struct},
            {"action_rows_equal_the_struct", t_action_rows_equal_the_struct},
            {"closed_rows_equal_the_struct", t_closed_rows_equal_the_struct},
            {"viewer_rows_equal_the_struct", t_viewer_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_border_and_use", t_entries_carry_their_fixed_size_border_and_use},
            {"only_action_has_a_tail", t_only_action_has_a_tail},
            {"payload_maxima_equal_the_plan", t_payload_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"close_reasons_keep_their_values", t_close_reasons_keep_their_values},
            {"viewer_words_keep_their_values", t_viewer_words_keep_their_values})
