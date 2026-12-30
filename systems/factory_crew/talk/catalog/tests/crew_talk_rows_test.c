#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/talk/catalog/tests/crew_talk_kit.h"

typedef struct crew_talk_row {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} crew_talk_row;

typedef struct crew_talk_layout {
    const char *name;
    const crew_talk_row *rows;
    size_t row_count;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} crew_talk_layout;

static const crew_talk_row talk_said_rows[] = {
    {"from_run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"goal", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"about", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"text_bytes", EV_U16, EV_TAIL_PART, 40, 1, true, 1, 4096},
    {"kind", EV_U8, EV_PLAIN, 42, 1, true, 1, 5},
    {"choices", EV_U8, EV_PLAIN, 43, 1, true, 0, 4},
    {"default_choice", EV_U8, EV_PLAIN, 44, 1, true, 0, 4},
    {"can_undo", EV_U8, EV_PLAIN, 45, 1, true, 0, 2},
    {"reserved", EV_U8, EV_RESERVED, 46, 2, false, 0, 0},
};

static const crew_talk_row talk_refused_rows[] = {
    {"from_run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 16, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const crew_talk_row talk_given_rows[] = {
    {"said", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"how", EV_U8, EV_PLAIN, 16, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const crew_talk_row talk_answered_rows[] = {
    {"said", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"author", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"text_bytes", EV_U16, EV_TAIL_PART, 16, 1, true, 0, 4096},
    {"by_whom", EV_U8, EV_PLAIN, 18, 1, true, 1, 4},
    {"choice", EV_U8, EV_PLAIN, 19, 1, true, 0, 4},
    {"text_seal", EV_U8, EV_PLAIN, 20, 1, true, 0, 255},
    {"reserved", EV_U8, EV_RESERVED, 21, 3, false, 0, 0},
};

static const crew_talk_row wait_asked_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"about", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"warm_s", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"context_tokens", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"what", EV_U8, EV_PLAIN, 32, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 33, 7, false, 0, 0},
};

static const crew_talk_row wait_over_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"result", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"why", EV_U8, EV_PLAIN, 24, 1, true, 1, 5},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const crew_talk_row tool_called_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"step", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"call_bytes", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"tool", EV_U16, EV_PLAIN, 20, 1, false, 0, 0},
    {"result", EV_U8, EV_PLAIN, 22, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 23, 1, false, 0, 0},
};

static const crew_talk_layout layouts[] = {
    {"talk.said", talk_said_rows, sizeof talk_said_rows / sizeof talk_said_rows[0], 48, 4096},
    {"talk.refused", talk_refused_rows, sizeof talk_refused_rows / sizeof talk_refused_rows[0], 24, 0},
    {"talk.given", talk_given_rows, sizeof talk_given_rows / sizeof talk_given_rows[0], 24, 0},
    {"talk.answered", talk_answered_rows, sizeof talk_answered_rows / sizeof talk_answered_rows[0], 24, 4096},
    {"talk.wait_asked", wait_asked_rows, sizeof wait_asked_rows / sizeof wait_asked_rows[0], 40, 0},
    {"talk.wait_over", wait_over_rows, sizeof wait_over_rows / sizeof wait_over_rows[0], 32, 0},
    {"talk.tool_called", tool_called_rows, sizeof tool_called_rows / sizeof tool_called_rows[0], 24, 0},
};

static void expect_row(ctest_t *test, const ev_field *field, const crew_talk_row *want) {
    CHECK_EQ_STR(test, field->name, want->name);
    CHECK_EQ_I64(test, field->scalar, want->scalar);
    CHECK_EQ_I64(test, field->role, want->role);
    CHECK_EQ_U64(test, field->offset, want->offset);
    CHECK_EQ_U64(test, field->count, want->count);
    CHECK_EQ_I64(test, field->bounded, want->bounded);
    CHECK_EQ_I64(test, field->low, want->low);
    CHECK_EQ_I64(test, field->high, want->high);
}

static void t_the_layouts_are_those_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof layouts / sizeof layouts[0], CREW_TALK_OWN_ENTRIES);
    for (size_t index = 0; index < sizeof layouts / sizeof layouts[0]; index++) {
        const crew_talk_layout *want = &layouts[index];
        const ev_entry *entry = crew_talk_catalog.entries[index];
        CHECK_EQ_STR(test, entry->name, want->name);
        CHECK_EQ_U64(test, entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, entry->tail, want->tail_bytes > 0 ? EV_TAIL_TEXT : EV_TAIL_NONE);
        CHECK_EQ_U64(test, entry->tail_max_bytes, want->tail_bytes);
        CHECK_EQ_U64(test, entry->field_count, want->row_count);
        for (size_t place = 0; place < want->row_count && place < entry->field_count; place++) {
            expect_row(test, &entry->fields[place], &want->rows[place]);
        }
    }
}

static void t_every_entry_can_be_folded_by_a_shared_book(ctest_t *test) {
    for (size_t index = 0; index < CREW_TALK_OWN_ENTRIES; index++) {
        CHECK_EQ_I64(test, crew_talk_catalog.entries[index]->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, crew_talk_catalog.entries[index]->use, EV_CONSUMED);
    }
}

CTEST_SUITE("crew_talk_rows",
            {"the_layouts_are_those_of_the_plan", t_the_layouts_are_those_of_the_plan},
            {"every_entry_can_be_folded_by_a_shared_book", t_every_entry_can_be_folded_by_a_shared_book})
