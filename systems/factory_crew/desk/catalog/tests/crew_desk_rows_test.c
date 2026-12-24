#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/desk/catalog/tests/crew_desk_kit.h"

typedef struct crew_desk_row {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} crew_desk_row;

typedef struct crew_desk_part {
    const crew_desk_row *rows;
    size_t row_count;
    uint32_t bytes;
} crew_desk_part;

typedef struct crew_desk_layout {
    const char *name;
    ev_border border;
    crew_desk_part fixed;
    crew_desk_part record;
    uint32_t records_most;
} crew_desk_layout;

static const crew_desk_row chat_picture_rows[] = {
    {"digest", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
};

static const crew_desk_row chat_piece_rows[] = {
    {"words_digest", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"words_bytes", EV_U32, EV_PLAIN, 32, 1, true, 0, 16424},
    {"by_whom", EV_U8, EV_PLAIN, 36, 1, true, 1, 2},
    {"words_seal", EV_U8, EV_PLAIN, 37, 1, true, 0, 255},
    {"pictures", EV_U8, EV_PLAIN, 38, 1, true, 0, 3},
    {"reserved", EV_U8, EV_RESERVED, 39, 1, false, 0, 0},
};

static const crew_desk_row chat_opened_rows[] = {
    {"person", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"project", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 20, 4, false, 0, 0},
};

static const crew_desk_row chat_said_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"words_digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"words_bytes", EV_U32, EV_PLAIN, 56, 1, true, 0, 4136},
    {"pictures", EV_U8, EV_TAIL_COUNT, 60, 1, true, 0, 3},
    {"device", EV_U8, EV_PLAIN, 61, 1, true, 0, 32},
    {"words_seal", EV_U8, EV_PLAIN, 62, 1, true, 0, 255},
    {"reserved", EV_U8, EV_RESERVED, 63, 1, false, 0, 0},
};

static const crew_desk_row chat_answer_wanted_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"entries", EV_U8, EV_TAIL_COUNT, 24, 1, true, 1, 20},
    {"attempt", EV_U8, EV_PLAIN, 25, 1, true, 1, 32},
    {"reserved", EV_U8, EV_RESERVED, 26, 6, false, 0, 0},
};

static const crew_desk_row chat_answered_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"words_digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"words_bytes", EV_U32, EV_PLAIN, 56, 1, true, 1, 16424},
    {"cards", EV_U8, EV_PLAIN, 60, 1, true, 0, 6},
    {"worst_origin", EV_U8, EV_PLAIN, 61, 1, true, 1, 4},
    {"words_seal", EV_U8, EV_PLAIN, 62, 1, true, 0, 255},
    {"reserved", EV_U8, EV_RESERVED, 63, 1, false, 0, 0},
};

static const crew_desk_row chat_unanswered_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 32, 1, true, 1, 7},
    {"reserved", EV_U8, EV_RESERVED, 33, 7, false, 0, 0},
};

static const crew_desk_row chat_packed_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"first_entry", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"last_entry", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"page_digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"before_digest", EV_U8, EV_PLAIN, 56, 32, false, 0, 0},
};

static const crew_desk_row chat_closed_rows[] = {
    {"talk", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"why", EV_U8, EV_PLAIN, 16, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const crew_desk_layout layouts[] = {
    {.name = "desk.chat_opened", .border = EV_EXTERNAL,
     .fixed = {chat_opened_rows, sizeof chat_opened_rows / sizeof chat_opened_rows[0], 24}},
    {.name = "desk.chat_said", .border = EV_EXTERNAL,
     .fixed = {chat_said_rows, sizeof chat_said_rows / sizeof chat_said_rows[0], 64},
     .record = {chat_picture_rows, sizeof chat_picture_rows / sizeof chat_picture_rows[0], 32}, .records_most = 3},
    {.name = "desk.chat_answer_wanted", .border = EV_EXTERNAL,
     .fixed = {chat_answer_wanted_rows, sizeof chat_answer_wanted_rows / sizeof chat_answer_wanted_rows[0], 32},
     .record = {chat_piece_rows, sizeof chat_piece_rows / sizeof chat_piece_rows[0], 40}, .records_most = 20},
    {.name = "desk.chat_answered", .border = EV_EXTERNAL,
     .fixed = {chat_answered_rows, sizeof chat_answered_rows / sizeof chat_answered_rows[0], 64}},
    {.name = "desk.chat_unanswered", .border = EV_EXTERNAL,
     .fixed = {chat_unanswered_rows, sizeof chat_unanswered_rows / sizeof chat_unanswered_rows[0], 40}},
    {.name = "desk.chat_packed", .border = EV_INTERNAL,
     .fixed = {chat_packed_rows, sizeof chat_packed_rows / sizeof chat_packed_rows[0], 88}},
    {.name = "desk.chat_closed", .border = EV_EXTERNAL,
     .fixed = {chat_closed_rows, sizeof chat_closed_rows / sizeof chat_closed_rows[0], 24}},
};

static void expect_row(ctest_t *test, const ev_field *field, const crew_desk_row *want) {
    CHECK_EQ_STR(test, field->name, want->name);
    CHECK_EQ_I64(test, field->scalar, want->scalar);
    CHECK_EQ_I64(test, field->role, want->role);
    CHECK_EQ_U64(test, field->offset, want->offset);
    CHECK_EQ_U64(test, field->count, want->count);
    CHECK_EQ_I64(test, field->bounded, want->bounded);
    CHECK_EQ_I64(test, field->low, want->low);
    CHECK_EQ_I64(test, field->high, want->high);
}

static void expect_part(ctest_t *test, const ev_field *fields, uint16_t count, const crew_desk_part *want) {
    CHECK_EQ_U64(test, count, want->row_count);
    for (size_t place = 0; place < want->row_count && place < count; place++) {
        expect_row(test, &fields[place], &want->rows[place]);
    }
}

static void t_the_layouts_are_those_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof layouts / sizeof layouts[0], CREW_DESK_OWN_ENTRIES);
    for (size_t index = 0; index < sizeof layouts / sizeof layouts[0]; index++) {
        const crew_desk_layout *want = &layouts[index];
        const ev_entry *entry = crew_desk_catalog.entries[index];
        CHECK_EQ_STR(test, entry->name, want->name);
        CHECK_EQ_U64(test, entry->fixed_bytes, want->fixed.bytes);
        CHECK_EQ_I64(test, entry->tail, want->records_most > 0 ? EV_TAIL_RECORDS : EV_TAIL_NONE);
        CHECK_EQ_U64(test, entry->tail_record_bytes, want->record.bytes);
        CHECK_EQ_U64(test, entry->tail_max_bytes, want->records_most * want->record.bytes);
        expect_part(test, entry->fields, entry->field_count, &want->fixed);
        expect_part(test, entry->tail_fields, entry->tail_field_count, &want->record);
    }
}

static void t_only_the_page_stays_inside(ctest_t *test) {
    for (size_t index = 0; index < CREW_DESK_OWN_ENTRIES; index++) {
        CHECK_EQ_I64(test, crew_desk_catalog.entries[index]->border, layouts[index].border);
        CHECK_EQ_I64(test, crew_desk_catalog.entries[index]->use, EV_CONSUMED);
    }
}

CTEST_SUITE("crew_desk_rows",
            {"the_layouts_are_those_of_the_plan", t_the_layouts_are_those_of_the_plan},
            {"only_the_page_stays_inside", t_only_the_page_stays_inside})
