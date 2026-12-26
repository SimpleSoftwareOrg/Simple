#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/docs/catalog/docs_catalog.h"

typedef struct docs_pin {
    uint32_t held;
    uint32_t wanted;
} docs_pin;

static void expect_pins(ctest_t *test, const docs_pin *pins, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_U64(test, pins[index].held, pins[index].wanted);
}

static void t_the_sizes_have_their_numbers(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_DIGEST_BYTES, 32}, {DOCS_SHORT_ID_BYTES, 20}, {DOCS_TEXT_MOST, 65536}, {DOCS_TITLE_MOST, 200}, {DOCS_WHY_PLAIN_MOST, 256},
        {DOCS_WHY_MOST, 296}, {DOCS_SEAL_ADDS, 28}, {DOCS_TARGET_MOST, 512}, {DOCS_FOLDERS_BYTES_MOST, 8192}, {DOCS_FORM_REASON_MOST, 63},
        {DOCS_TITLE_TAIL_MOST, 240}, {DOCS_WHY_TAIL_MOST, 552}, {DOCS_TARGET_TAIL_MOST, 552}, {DOCS_WANTED_TAIL_MOST, 792},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

static void t_kinds_classes_and_callers_have_their_numbers(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_PLAN, 1}, {DOCS_DESIGN, 2}, {DOCS_DECISION, 3}, {DOCS_RESEARCH, 4}, {DOCS_REPORT, 5}, {DOCS_RUNBOOK, 6},
        {DOCS_FOR_TEAM, 1}, {DOCS_FOR_OWNER, 2},
        {DOCS_BY_OWNER, 1}, {DOCS_BY_USER, 2}, {DOCS_BY_AGENT, 3}, {DOCS_BY_PROGRAM, 4}, {DOCS_BY_OUTSIDE, 5},
        {DOCS_FROM_OWNER, 1}, {DOCS_FROM_USER, 2}, {DOCS_FROM_FACTORY, 3}, {DOCS_FROM_FOREIGN, 4},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

static void t_every_state_and_cause_has_its_number(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_DRAFT, 1}, {DOCS_CURRENT, 2}, {DOCS_REPLACED, 3}, {DOCS_WITHDRAWN, 4},
        {DOCS_CAUSE_CALL, 1}, {DOCS_CAUSE_APPROVED, 2}, {DOCS_CAUSE_PERSON, 3}, {DOCS_CAUSE_SILENCE, 4}, {DOCS_CAUSE_STANDING_YES, 5},
        {DOCS_CAUSE_AGENT, 6}, {DOCS_CAUSE_NEWER_DESIGN, 7}, {DOCS_CAUSE_MOVED_IN, 8},
        {DOCS_HOW_APPROVED, 1}, {DOCS_HOW_PERSON, 2}, {DOCS_HOW_SILENCE, 3}, {DOCS_HOW_STANDING_YES, 4}, {DOCS_HOW_AGENT, 5},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

static void t_every_relation_and_target_has_its_number(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_ABOUT, 1}, {DOCS_DESCRIBES, 2}, {DOCS_SOURCE, 3}, {DOCS_SHOWS, 4}, {DOCS_NAMES, 5}, {DOCS_FOLLOWS, 6}, {DOCS_WOULD_REPLACE, 7},
        {DOCS_TARGET_DOCUMENT, 1}, {DOCS_TARGET_ITEM, 2}, {DOCS_TARGET_FOLDER, 3}, {DOCS_TARGET_ADDRESS, 4}, {DOCS_TARGET_PAGES, 5},
        {DOCS_MADE_BY_CALL, 1}, {DOCS_MADE_BY_TEXT, 2}, {DOCS_MADE_BY_APPROVAL, 3},
        {DOCS_LEFT_REPLACED, 1}, {DOCS_LEFT_WITHDRAWN, 2}, {DOCS_LEFT_DECISION, 3}, {DOCS_LEFT_DESIGN, 4},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

static void t_every_answer_of_a_store_and_a_waiting_has_its_number(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_WAY_IN_THE_CALL, 1}, {DOCS_WAY_LAID_DOWN, 2},
        {DOCS_TAKEN, 1}, {DOCS_TAKEN_KEY, 2}, {DOCS_TAKEN_NOT_LOOKED, 3}, {DOCS_TAKEN_NO_FILE, 4}, {DOCS_TAKEN_TOO_LONG, 5},
        {DOCS_TAKEN_OTHER_DIGEST, 6}, {DOCS_TAKEN_NO_ANSWER, 7}, {DOCS_TAKEN_STORE, 8},
        {DOCS_PAPER_DESIGN, 1}, {DOCS_PAPER_DECISION, 2}, {DOCS_PAPER_PAGES, 3},
        {DOCS_WAITS_FOR_ROOM, 1}, {DOCS_WAITS_FOR_DESIGN, 2}, {DOCS_WAITS_IN_THE_LOG, 3},
        {DOCS_CLOSED_APPROVED, 1}, {DOCS_CLOSED_DONE, 2}, {DOCS_CLOSED_DROPPED, 3}, {DOCS_CLOSED_DOUBLE, 4}, {DOCS_CLOSED_REPLACED, 5},
        {DOCS_CLOSED_ALREADY_DONE, 6}, {DOCS_CLOSED_HOW_MOST, 16},
        {DOCS_LANDED_BY_PROGRAM, 1}, {DOCS_LANDED_BY_ORDER, 2},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

static void t_every_refusal_and_choice_has_its_number(ctest_t *test) {
    static const docs_pin pins[] = {
        {DOCS_REFUSED_NEWER_VERSION, 1}, {DOCS_REFUSED_NOT_THERE, 2}, {DOCS_REFUSED_NOT_SEEN, 3}, {DOCS_REFUSED_OWNER_DECIDES, 4},
        {DOCS_REFUSED_CIRCLE, 5}, {DOCS_REFUSED_OTHER_NOT_THERE, 6}, {DOCS_REFUSED_STATE, 7}, {DOCS_REFUSED_LEFT, 8}, {DOCS_REFUSED_BOOK_FULL, 9},
        {DOCS_REFUSED_LINKS_FULL, 10}, {DOCS_REFUSED_TARGETS_FULL, 11}, {DOCS_REFUSED_LIST_FULL, 12}, {DOCS_REFUSED_STORE, 13},
        {DOCS_REFUSED_BAD_TEXT, 14}, {DOCS_REFUSED_BAD_FORM, 15}, {DOCS_REFUSED_TOO_MANY_SAVES, 16}, {DOCS_REFUSED_FIELDS, 17},
        {DOCS_REFUSED_PAGES_ALONE, 18}, {DOCS_REFUSED_CALLER, 19}, {DOCS_REFUSED_OLDER_PAPER, 20}, {DOCS_REFUSED_SAME_TEXT, 21},
        {DOCS_WHAT_WRITE, 1}, {DOCS_WHAT_STATE, 2}, {DOCS_WHAT_LINK, 3}, {DOCS_WHAT_CONFIRM, 4}, {DOCS_WHAT_CHANGE, 5}, {DOCS_WHAT_PAPER, 6},
        {DOCS_WHAT_FORM, 7}, {DOCS_WHAT_LANDING, 8},
        {DOCS_CHANGED_TITLE, 1}, {DOCS_CHANGED_PROJECT, 2}, {DOCS_CHANGED_KIND, 4}, {DOCS_CHANGED_CLASS, 8}, {DOCS_CHANGED_ALL, 15},
    };
    expect_pins(test, pins, sizeof pins / sizeof pins[0]);
}

CTEST_SUITE("docs_codes",
            {"the_sizes_have_their_numbers", t_the_sizes_have_their_numbers},
            {"kinds_classes_and_callers_have_their_numbers", t_kinds_classes_and_callers_have_their_numbers},
            {"every_state_and_cause_has_its_number", t_every_state_and_cause_has_its_number},
            {"every_relation_and_target_has_its_number", t_every_relation_and_target_has_its_number},
            {"every_answer_of_a_store_and_a_waiting_has_its_number", t_every_answer_of_a_store_and_a_waiting_has_its_number},
            {"every_refusal_and_choice_has_its_number", t_every_refusal_and_choice_has_its_number})
