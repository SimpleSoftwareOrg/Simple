#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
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

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    size_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_most;
} entry_expect;

static const row_expect raise_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"source", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"opens_number", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"place", EV_U32, EV_PLAIN, 36, 1, false, 0, 0},
    {"until_s", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"holds_up", EV_U32, EV_PLAIN, 44, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 48, 1, true, 1, UINT16_MAX},
    {"title_bytes", EV_U16, EV_TAIL_PART, 50, 1, true, 1, 96},
    {"words_bytes", EV_U16, EV_TAIL_PART, 52, 1, true, 0, 480},
    {"choices_bytes", EV_U16, EV_TAIL_PART, 54, 1, true, 0, 405},
    {"source_system", EV_U8, EV_PLAIN, 56, 1, true, 1, 16},
    {"opens", EV_U8, EV_PLAIN, 57, 1, false, 0, 0},
    {"facts", EV_U8, EV_PLAIN, 58, 1, true, 0, 7},
    {"choices", EV_U8, EV_PLAIN, 59, 1, true, 0, 5},
    {"proposal", EV_U8, EV_PLAIN, 60, 1, true, 0, 5},
    {"can_undo", EV_U8, EV_PLAIN, 61, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 62, 10, false, 0, 0},
};

static const row_expect over_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"source", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 28, 1, true, 1, UINT16_MAX},
    {"source_system", EV_U8, EV_PLAIN, 30, 1, true, 1, 16},
    {"how", EV_U8, EV_PLAIN, 31, 1, true, 1, 3},
};

static const row_expect answer_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"change", EV_U16, EV_PLAIN, 12, 1, true, 1, UINT16_MAX},
    {"note_bytes", EV_U16, EV_TAIL_PART, 14, 1, true, 0, 2000},
    {"choice", EV_U8, EV_PLAIN, 16, 1, true, 0, 5},
    {"way", EV_U8, EV_PLAIN, 17, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 18, 6, false, 0, 0},
};

static const row_expect later_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"until_s", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
};

static const row_expect habits_rows[] = {
    {"person", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"night_from", EV_U16, EV_PLAIN, 4, 1, true, 0, 1439},
    {"night_to", EV_U16, EV_PLAIN, 6, 1, true, 0, 1439},
    {"send_at", EV_U16, EV_PLAIN, 8, 3, true, 0, 1439},
    {"report_at", EV_U16, EV_PLAIN, 14, 1, true, 0, 1439},
    {"sounds", EV_U8, EV_PLAIN, 16, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const row_expect repaired_rows[] = {
    {"person", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 4, 1, true, 1, UINT16_MAX},
    {"way", EV_U8, EV_PLAIN, 6, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 7, 9, false, 0, 0},
};

static const row_expect kept_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"since_s", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"change", EV_U16, EV_PLAIN, 12, 1, true, 1, UINT16_MAX},
    {"level", EV_U8, EV_PLAIN, 14, 1, true, 1, 3},
    {"step", EV_U8, EV_PLAIN, 15, 1, true, 1, 4},
    {"raise.subject", EV_U8, EV_PLAIN, 16, 16, false, 0, 0},
    {"raise.source", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"raise.opens_number", EV_U64, EV_PLAIN, 40, 1, false, 0, 0},
    {"raise.person", EV_U32, EV_PLAIN, 48, 1, false, 0, 0},
    {"raise.place", EV_U32, EV_PLAIN, 52, 1, false, 0, 0},
    {"raise.until_s", EV_U32, EV_PLAIN, 56, 1, false, 0, 0},
    {"raise.holds_up", EV_U32, EV_PLAIN, 60, 1, false, 0, 0},
    {"raise.kind", EV_U16, EV_PLAIN, 64, 1, true, 1, UINT16_MAX},
    {"raise.title_bytes", EV_U16, EV_TAIL_PART, 66, 1, true, 1, 96},
    {"raise.words_bytes", EV_U16, EV_TAIL_PART, 68, 1, true, 0, 480},
    {"raise.choices_bytes", EV_U16, EV_TAIL_PART, 70, 1, true, 0, 405},
    {"raise.source_system", EV_U8, EV_PLAIN, 72, 1, true, 1, 16},
    {"raise.opens", EV_U8, EV_PLAIN, 73, 1, false, 0, 0},
    {"raise.facts", EV_U8, EV_PLAIN, 74, 1, true, 0, 7},
    {"raise.choices", EV_U8, EV_PLAIN, 75, 1, true, 0, 5},
    {"raise.proposal", EV_U8, EV_PLAIN, 76, 1, true, 0, 5},
    {"raise.can_undo", EV_U8, EV_PLAIN, 77, 1, true, 0, 1},
    {"raise.reserved", EV_U8, EV_RESERVED, 78, 10, false, 0, 0},
};

static const row_expect closed_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"source", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"source_system", EV_U8, EV_PLAIN, 20, 1, true, 0, 16},
    {"how", EV_U8, EV_PLAIN, 21, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 22, 2, false, 0, 0},
};

static const row_expect refused_rows[] = {
    {"subject", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"number", EV_U64, EV_PLAIN, 16, 1, true, 0, UINT32_MAX},
    {"kind", EV_U16, EV_PLAIN, 24, 1, false, 0, 0},
    {"change", EV_U16, EV_PLAIN, 26, 1, false, 0, 0},
    {"request", EV_U8, EV_PLAIN, 28, 1, true, 1, 8},
    {"reason", EV_U8, EV_PLAIN, 29, 1, true, 1, 15},
    {"reserved", EV_U8, EV_RESERVED, 30, 2, false, 0, 0},
};

static const row_expect answered_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"subject", EV_U8, EV_PLAIN, 8, 16, false, 0, 0},
    {"source", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"opens_number", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 44, 1, true, 1, UINT16_MAX},
    {"change", EV_U16, EV_PLAIN, 46, 1, true, 1, UINT16_MAX},
    {"note_bytes", EV_U16, EV_TAIL_PART, 48, 1, true, 0, 2000},
    {"source_system", EV_U8, EV_PLAIN, 50, 1, true, 1, 16},
    {"opens", EV_U8, EV_PLAIN, 51, 1, false, 0, 0},
    {"choice", EV_U8, EV_PLAIN, 52, 1, true, 0, 5},
    {"way", EV_U8, EV_PLAIN, 53, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 54, 10, false, 0, 0},
};

static const row_expect look_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"sign", EV_U8, EV_PLAIN, 12, 1, true, 1, 2},
    {"what", EV_U8, EV_PLAIN, 13, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 14, 2, false, 0, 0},
};

static const row_expect handed_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"to_whom", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"until_s", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 20, 1, true, 1, UINT16_MAX},
    {"change", EV_U16, EV_PLAIN, 22, 1, true, 1, UINT16_MAX},
    {"step", EV_U8, EV_PLAIN, 24, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const row_expect mistaken_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"change", EV_U16, EV_PLAIN, 12, 1, true, 1, UINT16_MAX},
    {"reserved", EV_U8, EV_RESERVED, 14, 2, false, 0, 0},
};

static const row_expect send_wanted_rows[] = {
    {"message", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"count", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"level", EV_U8, EV_PLAIN, 16, 1, true, 1, 3},
    {"sound", EV_U8, EV_PLAIN, 17, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 18, 6, false, 0, 0},
};

static const row_expect sent_rows[] = {
    {"message", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"count", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"result", EV_U8, EV_PLAIN, 16, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const row_expect figures_rows[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"had", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"used", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"goal", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"day", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"missing_minutes", EV_U16, EV_PLAIN, 36, 1, false, 0, 0},
    {"what", EV_U8, EV_PLAIN, 38, 1, true, 1, 2},
    {"unit", EV_U8, EV_PLAIN, 39, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 40, 8, false, 0, 0},
};

static const row_expect report_made_rows[] = {
    {"person", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"from_s", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"until_s", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"count", EV_U8, EV_TAIL_COUNT, 12, 1, true, 0, 240},
    {"sort", EV_U8, EV_PLAIN, 13, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 14, 2, false, 0, 0},
    {"section_counts", EV_U16, EV_PLAIN, 16, 8, false, 0, 0},
};

static const row_expect day_spent_rows[] = {
    {"day", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 4, 1, true, 1, UINT32_MAX},
    {"seconds", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"decisions", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 16, 8, false, 0, 0},
};

static const row_expect kind_held_rows[] = {
    {"day", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"entries", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"false_alarms", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 16, 1, true, 1, UINT16_MAX},
    {"held", EV_U8, EV_PLAIN, 18, 1, true, 0, 1},
    {"way", EV_U8, EV_PLAIN, 19, 1, true, 0, 3},
    {"reserved", EV_U8, EV_RESERVED, 20, 4, false, 0, 0},
};

static const row_expect report_row_rows[] = {
    {"entry", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"change", EV_U16, EV_PLAIN, 4, 1, true, 1, UINT16_MAX},
    {"section", EV_U8, EV_PLAIN, 6, 1, true, 1, 8},
    {"reserved", EV_U8, EV_RESERVED, 7, 1, false, 0, 0},
};

static const entry_expect entries[] = {
    {&notice_raise_entry, "notice.raise", raise_rows, sizeof raise_rows / sizeof raise_rows[0], 72, EV_TAIL_TEXT, 1024},
    {&notice_over_entry, "notice.over", over_rows, sizeof over_rows / sizeof over_rows[0], 32, EV_TAIL_NONE, 0},
    {&notice_answer_entry, "notice.answer", answer_rows, sizeof answer_rows / sizeof answer_rows[0], 24, EV_TAIL_TEXT, 2000},
    {&notice_later_entry, "notice.later", later_rows, sizeof later_rows / sizeof later_rows[0], 16, EV_TAIL_NONE, 0},
    {&notice_habits_entry, "notice.habits", habits_rows, sizeof habits_rows / sizeof habits_rows[0], 24, EV_TAIL_NONE, 0},
    {&notice_repaired_entry, "notice.repaired", repaired_rows, sizeof repaired_rows / sizeof repaired_rows[0], 16, EV_TAIL_NONE, 0},
    {&notice_kept_entry, "notice.kept", kept_rows, sizeof kept_rows / sizeof kept_rows[0], 88, EV_TAIL_TEXT, 1024},
    {&notice_closed_entry, "notice.closed", closed_rows, sizeof closed_rows / sizeof closed_rows[0], 24, EV_TAIL_NONE, 0},
    {&notice_refused_entry, "notice.refused", refused_rows, sizeof refused_rows / sizeof refused_rows[0], 32, EV_TAIL_NONE, 0},
    {&notice_answered_entry, "notice.answered", answered_rows, sizeof answered_rows / sizeof answered_rows[0], 64, EV_TAIL_TEXT, 2000},
    {&notice_look_entry, "notice.look", look_rows, sizeof look_rows / sizeof look_rows[0], 16, EV_TAIL_NONE, 0},
    {&notice_handed_entry, "notice.handed", handed_rows, sizeof handed_rows / sizeof handed_rows[0], 32, EV_TAIL_NONE, 0},
    {&notice_mistaken_entry, "notice.mistaken", mistaken_rows, sizeof mistaken_rows / sizeof mistaken_rows[0], 16, EV_TAIL_NONE, 0},
    {&notice_send_wanted_entry, "notice.send_wanted", send_wanted_rows, sizeof send_wanted_rows / sizeof send_wanted_rows[0], 24, EV_TAIL_NONE, 0},
    {&notice_sent_entry, "notice.sent", sent_rows, sizeof sent_rows / sizeof sent_rows[0], 24, EV_TAIL_NONE, 0},
    {&notice_figures_entry, "notice.figures", figures_rows, sizeof figures_rows / sizeof figures_rows[0], 48, EV_TAIL_NONE, 0},
    {&notice_report_made_entry, "notice.report_made", report_made_rows, sizeof report_made_rows / sizeof report_made_rows[0], 32, EV_TAIL_RECORDS, 1920},
    {&notice_day_spent_entry, "notice.day_spent", day_spent_rows, sizeof day_spent_rows / sizeof day_spent_rows[0], 24, EV_TAIL_NONE, 0},
    {&notice_kind_held_entry, "notice.kind_held", kind_held_rows, sizeof kind_held_rows / sizeof kind_held_rows[0], 24, EV_TAIL_NONE, 0},
};

static const size_t entry_count = sizeof entries / sizeof entries[0];

static void expect_rows(ctest_t *test, const ev_field *fields, const row_expect *want, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, fields[index].name, want[index].name);
        CHECK_EQ_I64(test, fields[index].scalar, want[index].scalar);
        CHECK_EQ_I64(test, fields[index].role, want[index].role);
        CHECK_EQ_U64(test, fields[index].offset, want[index].offset);
        CHECK_EQ_U64(test, fields[index].count, want[index].count);
        CHECK_EQ_I64(test, fields[index].bounded, want[index].bounded);
        CHECK_EQ_I64(test, fields[index].low, want[index].low);
        CHECK_EQ_I64(test, fields[index].high, want[index].high);
    }
}

static void t_the_rows_of_every_entry_equal_the_table(ctest_t *test) {
    for (size_t index = 0; index < entry_count; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        if (want->entry->field_count == want->row_count) {
            expect_rows(test, want->entry->fields, want->rows, want->row_count);
        }
    }
}

static void t_every_entry_is_external_and_has_its_tail(ctest_t *test) {
    CHECK_EQ_U64(test, notice_library.entry_count, entry_count);
    for (size_t index = 0; index < entry_count; index++) {
        const ev_entry *entry = entries[index].entry;
        CHECK(test, notice_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, entries[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, entries[index].tail_most);
    }
}

static void t_the_rows_of_a_report_have_8_bytes(ctest_t *test) {
    size_t count = sizeof report_row_rows / sizeof report_row_rows[0];
    CHECK_EQ_U64(test, notice_report_made_entry.tail_record_bytes, 8);
    CHECK_EQ_U64(test, notice_report_made_entry.tail_field_count, count);
    expect_rows(test, notice_report_made_entry.tail_fields, report_row_rows, count);
}

static void t_what_is_kept_holds_all_of_what_was_raised(ctest_t *test) {
    size_t first = notice_kept_entry.field_count - notice_raise_entry.field_count;
    CHECK_EQ_U64(test, offsetof(notice_kept, raise), 16);
    for (size_t index = 0; index < notice_raise_entry.field_count; index++) {
        const ev_field *raised = &notice_raise_entry.fields[index];
        const ev_field *kept = &notice_kept_entry.fields[first + index];
        CHECK_EQ_STR(test, kept->name + sizeof "raise." - 1, raised->name);
        CHECK_EQ_U64(test, kept->offset, raised->offset + offsetof(notice_kept, raise));
        CHECK_EQ_I64(test, kept->low, raised->low);
        CHECK_EQ_I64(test, kept->high, raised->high);
    }
}

CTEST_SUITE("notice_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_has_its_tail", t_every_entry_is_external_and_has_its_tail},
            {"the_rows_of_a_report_have_8_bytes", t_the_rows_of_a_report_have_8_bytes},
            {"what_is_kept_holds_all_of_what_was_raised", t_what_is_kept_holds_all_of_what_was_raised})
