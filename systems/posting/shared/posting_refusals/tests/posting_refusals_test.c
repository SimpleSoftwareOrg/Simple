#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_refusals/posting_refusals.h"

enum { BEGINNING_ROOM = 256 };

static char beginning[BEGINNING_ROOM];

static core_str_t full_of(posting_refusal row) {
    const char *parts[] = {row.lead, row.start, row.part == NULL ? "" : row.part};
    size_t used = 0;
    for (uint32_t index = 0; index < 3; index++) {
        size_t length = strlen(parts[index]);
        if (used + length >= sizeof beginning) return (core_str_t){NULL, 0};
        memcpy(beginning + used, parts[index], length);
        used += length;
    }
    return (core_str_t){beginning, used};
}

static void check_entry(ctest_t *test, uint8_t tool, uint32_t index) {
    const posting_refusal row = posting_refusals_at(tool, index);
    if (row.start == NULL) return;
    CHECK(test, row.lead != NULL && (row.start[0] != '\0' || row.part != NULL));
    CHECK(test, row.part == NULL || row.part[0] != '\0');
    CHECK_EQ_U64(test, posting_refusals_find(tool, full_of(row)), index);
}

static void t_every_entry_is_found_as_itself(ctest_t *test) {
    CHECK_EQ_U64(test, posting_refusals_count(), POSTING_REFUSALS);
    for (uint8_t tool = 0; tool < POSTING_REFUSALS_TOOLS; tool++) {
        for (uint32_t index = 0; index < POSTING_REFUSALS; index++) check_entry(test, tool, index);
    }
}

static void t_every_id_belongs_to_a_tool(ctest_t *test) {
    for (uint32_t index = 0; index < POSTING_REFUSALS; index++) {
        const posting_refusal approve = posting_refusals_at(POSTING_REFUSALS_APPROVE, index);
        const posting_refusal plan = posting_refusals_at(POSTING_REFUSALS_PLAN, index);
        CHECK(test, approve.start != NULL || plan.start != NULL);
    }
}

static void t_the_longest_beginning_wins(ctest_t *test) {
    const core_str_t text = core_str_from_cstr("Not planned: the event was hidden in the calendar after the approval, and it is published again.");
    const core_str_t shorter = core_str_from_cstr("Not planned: the event was hidden after the approval.");
    CHECK(test, posting_refusals_find(POSTING_REFUSALS_PLAN, text) != posting_refusals_find(POSTING_REFUSALS_PLAN, shorter));
    CHECK(test, posting_refusals_find(POSTING_REFUSALS_PLAN, text) < POSTING_REFUSALS);
}

static void t_nothing_is_found_for_an_unknown_text(ctest_t *test) {
    CHECK_EQ_U64(test, posting_refusals_find(POSTING_REFUSALS_APPROVE, core_str_from_cstr("Something new.")), POSTING_REFUSALS);
    CHECK_EQ_U64(test, posting_refusals_find(POSTING_REFUSALS_APPROVE, core_str_from_cstr("Not approved: ")), POSTING_REFUSALS);
    CHECK_EQ_U64(test, posting_refusals_find(POSTING_REFUSALS_PLAN, (core_str_t){NULL, 0}), POSTING_REFUSALS);
    CHECK(test, posting_refusals_at(POSTING_REFUSALS_TOOLS, 0).start == NULL);
    CHECK(test, posting_refusals_at(POSTING_REFUSALS_APPROVE, POSTING_REFUSALS).start == NULL);
}

CTEST_SUITE("posting_refusals",
            {"every_entry_is_found_as_itself", t_every_entry_is_found_as_itself},
            {"every_id_belongs_to_a_tool", t_every_id_belongs_to_a_tool},
            {"the_longest_beginning_wins", t_the_longest_beginning_wins},
            {"nothing_is_found_for_an_unknown_text", t_nothing_is_found_for_an_unknown_text})
