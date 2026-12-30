#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/tests/dumpkit.h"

enum { PRESS_LINES = 4, PRESS_LINE_ROOM = 512 };

typedef struct press_lines {
    char text[PRESS_LINES][PRESS_LINE_ROOM];
    size_t count;
} press_lines;

static press_lines press_said;
static press_book press_made;
static dump_new_writer press_writer;

static bool press_take(void *context, core_str_t text) {
    press_lines *lines = context;
    if (lines->count >= PRESS_LINES || text.len >= PRESS_LINE_ROOM) return false;
    memcpy(lines->text[lines->count], text.ptr, text.len);
    lines->text[lines->count][text.len] = 0;
    lines->count++;
    return true;
}

static void press_fill_row(press_row *row, uint64_t born, uint32_t person) {
    row->born = born;
    row->person = person;
    row->number[0] = born & UINT8_MAX;
    row->family = 2;
    row->action = 1;
    row->outcome = 2;
}

static void press_make(void) {
    memset(&press_said, 0, sizeof press_said);
    memset(&press_made, 0, sizeof press_made);
    press_fill_row(&press_made.rows[0], 9, 12);
    press_fill_row(&press_made.rows[3], 4, 11);
    memcpy(press_made.rows[3].args, "{\"a\":1}", 7);
    press_made.rows[3].args_bytes = 7;
    memcpy(press_made.rows[3].told, "Refused: no.", 12);
    press_made.rows[3].told_bytes = 12;
    press_made.rows[0].args_left_out = 1;
    press_made.rows[0].told_cut = 1;
    press_made.used_count = 2;
    press_made.next_order = 9;
}

static void t_press_rows_are_printed_oldest_first(ctest_t *test) {
    const dump_new_sink sink = {&press_said, press_take};
    press_make();
    dump_new_writer_init(&press_writer, NULL, sink);
    dump_new_press_book(&press_writer, &press_made);
    CHECK_EQ_I64(test, dump_new_status(&press_writer), DUMP_NEW_OK);
    CHECK_EQ_U64(test, press_said.count, 3);
    CHECK_EQ_STR(test, press_said.text[0],
                 "press.row number=04000000000000000000000000000000 person=11 family=2 action=1 outcome=2 "
                 "args=\"{\\x22a\\x22:1}\" not_kept=0 reason=\"Refused: no.\" cut=0");
    CHECK_EQ_STR(test, press_said.text[1],
                 "press.row number=09000000000000000000000000000000 person=12 family=2 action=1 outcome=2 "
                 "args=\"\" not_kept=1 reason=\"\" cut=1");
    CHECK_EQ_STR(test, press_said.text[2], "press.counts used=2 open=0 taken=9");
}

static void t_press_is_printed_only_when_asked(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_empty());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("press."), 0);
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_set_families(DUMP_NEW_PRESS);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("press.counts used=0 open=0 taken=0"), 1);
}

CTEST_SUITE("dump_new_press", {"rows_are_printed_oldest_first", t_press_rows_are_printed_oldest_first},
            {"printed_only_when_asked", t_press_is_printed_only_when_asked})
