#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { DOCUMENTS = 5, KINDS = 6, ITEM = 40 };

static uint8_t state_of(uint32_t document) {
    return docs_book_line(docsbook_now(), document)->state;
}

static bool has_mark(uint32_t document) {
    return docs_line_has_mark(docs_book_line(docsbook_now(), document));
}

static uint32_t write_current(uint8_t kind, uint8_t author_kind, const char *title) {
    uint32_t document = docsbook_write(kind, author_kind, title);
    return docsbook_set(document, DOCS_CURRENT, author_kind) == DOCS_ALLOWED ? document : 0;
}

static docs_answer save(uint32_t document, uint8_t author_kind, uint64_t text) {
    docs_version_set version = docsbook_version(document, author_kind, text);
    return docsbook_put(&docs_version_set_entry, &version, NULL);
}

static void t_r1_a_version_on_an_older_base_is_refused(ctest_t *test) {
    docs_version_set late;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Autumn"), 1);
    late = docsbook_version(1, DOCS_BY_USER, 11);
    CHECK_EQ_I64(test, save(1, DOCS_BY_USER, 10), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &late, NULL), DOCS_NEWER_VERSION);
    late.base = 3;
    late.version = 4;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &late, NULL), DOCS_NEWER_VERSION);
    CHECK_EQ_U64(test, docs_book_line(docsbook_now(), 1)->version, 2);
    CHECK_EQ_U64(test, docsbook_now()->counts.passed_over, 2);
    CHECK_EQ_I64(test, save(1, DOCS_BY_USER, 11), DOCS_ALLOWED);
}

static void t_r2_no_circle_of_two_or_five_documents(ctest_t *test) {
    (void)docsbook_open(0);
    for (uint32_t document = 1; document <= DOCUMENTS; document++) {
        CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), document);
    }
    CHECK_EQ_I64(test, docsbook_replace(1, 1, DOCS_BY_USER), DOCS_CIRCLE);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_replace(2, 1, DOCS_BY_USER), DOCS_CIRCLE);
    for (uint32_t document = 2; document < DOCUMENTS; document++) {
        CHECK_EQ_I64(test, docsbook_replace(document, document + 1, DOCS_BY_USER), DOCS_ALLOWED);
    }
    CHECK_EQ_I64(test, docsbook_replace(DOCUMENTS, 1, DOCS_BY_USER), DOCS_CIRCLE);
    CHECK_EQ_I64(test, docsbook_replace(DOCUMENTS, DOCUMENTS + 1, DOCS_BY_USER), DOCS_OTHER_NOT_THERE);
    CHECK_EQ_I64(test, state_of(DOCUMENTS), DOCS_CURRENT);
}

static void t_a_draft_or_a_withdrawn_document_replaces_nothing(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 2);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docsbook_set(2, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_STATE_FORBIDS);
}

static void t_r4_an_agent_cannot_replace_a_decision_of_an_owner(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_DECISION, DOCS_BY_OWNER, "One log"), 1);
    CHECK_EQ_U64(test, write_current(DOCS_DECISION, DOCS_BY_AGENT, "Two logs"), 2);
    for (uint8_t author = DOCS_BY_USER; author <= DOCS_BY_PROGRAM; author++) {
        CHECK_EQ_I64(test, docsbook_replace(1, 2, author), DOCS_OWNER_DECIDES);
        CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, author), DOCS_OWNER_DECIDES);
    }
    CHECK_EQ_I64(test, state_of(1), DOCS_CURRENT);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_line(docsbook_now(), 1)->by_document, 2);
}

static void t_r4_an_agent_cannot_write_into_a_decision_of_an_owner(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_DECISION, DOCS_BY_OWNER, "One log"), 1);
    CHECK_EQ_I64(test, save(1, DOCS_BY_AGENT, 10), DOCS_OWNER_DECIDES);
    CHECK_EQ_I64(test, save(1, DOCS_BY_OWNER, 10), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_OWNER, "Plan"), 2);
    CHECK_EQ_I64(test, save(2, DOCS_BY_AGENT, 11), DOCS_ALLOWED);
}

static void t_the_mark_of_an_owner_never_goes_off(ctest_t *test) {
    docs_changed changed = {.document = 1, .project = DOCSBOOK_PROJECT, .title_bytes = 1, .kind = DOCS_PLAN, .class = DOCS_FOR_TEAM,
                            .author_kind = DOCS_BY_OWNER, .said = DOCS_CHANGED_ALL};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_DECISION, DOCS_BY_AGENT, "Prices"), 1);
    CHECK(test, !has_mark(1));
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK(test, has_mark(1));
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_AGENT), DOCS_OWNER_DECIDES);
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &changed, "p"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, save(1, DOCS_BY_AGENT, 12), DOCS_ALLOWED);
    CHECK(test, has_mark(1));
    changed.kind = DOCS_DECISION;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &changed, "p"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, save(1, DOCS_BY_AGENT, 13), DOCS_OWNER_DECIDES);
}

static void t_an_owner_takes_over_a_current_decision(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_DECISION, DOCS_BY_AGENT, "Prices"), 1);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK(test, has_mark(1));
    CHECK_EQ_U64(test, docs_book_sheet(docsbook_now(), 1)->state_number, 3);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_OWNER), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_AGENT), DOCS_OWNER_DECIDES);
}

static void t_nobody_else_sets_current_to_current(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_DECISION, DOCS_BY_AGENT, "Prices"), 1);
    for (uint8_t author = DOCS_BY_USER; author <= DOCS_BY_PROGRAM; author++) {
        CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, author), DOCS_STATE_FORBIDS);
    }
}

static void t_only_the_ways_of_the_layout_are_open(ctest_t *test) {
    static const uint8_t open_ways[5][5] = {{0}, {0, 0, 1, 0, 1}, {0, 0, 0, 0, 1}, {0}, {0, 1, 1, 0, 0}};
    for (uint8_t from = DOCS_DRAFT; from <= DOCS_WITHDRAWN; from++) {
        for (uint8_t into = DOCS_DRAFT; into <= DOCS_WITHDRAWN; into++) {
            (void)docsbook_open(0);
            CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
            CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 2);
            if (from == DOCS_REPLACED) CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_ALLOWED);
            if (from == DOCS_CURRENT || from == DOCS_WITHDRAWN) CHECK_EQ_I64(test, docsbook_set(1, from, DOCS_BY_USER), DOCS_ALLOWED);
            if (into == DOCS_REPLACED) continue;
            CHECK_EQ_I64(test, docsbook_set(1, into, DOCS_BY_USER), open_ways[from][into] != 0 ? DOCS_ALLOWED : DOCS_STATE_FORBIDS);
        }
    }
}

static void t_what_was_replaced_comes_back_when_the_newer_one_is_withdrawn(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 2);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docsbook_set(2, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_line(docsbook_now(), 1)->by_document, 0);
}

static void t_a_state_that_was_not_there_before_changes_nothing(ctest_t *test) {
    docs_state_set event;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    event = docsbook_state(1, DOCS_WITHDRAWN, DOCS_BY_USER);
    event.before = DOCS_DRAFT;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &event, NULL), DOCS_STATE_FORBIDS);
    event.before = DOCS_CURRENT;
    event.version = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &event, NULL), DOCS_NEWER_VERSION);
    event.document = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &event, NULL), DOCS_NOT_THERE);
}

static void t_a_replaced_or_withdrawn_document_takes_no_version(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_U64(test, write_current(DOCS_PLAN, DOCS_BY_USER, "Plan"), 2);
    CHECK_EQ_I64(test, docsbook_replace(1, 2, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(2, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, save(1, DOCS_BY_USER, 11), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, save(2, DOCS_BY_USER, 12), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, save(3, DOCS_BY_USER, 13), DOCS_NOT_THERE);
}

static void t_an_agent_cannot_make_a_decision_with_the_mark_of_an_owner(ctest_t *test) {
    docs_changed event = {.document = 1, .project = DOCSBOOK_PROJECT, .title_bytes = 4, .kind = DOCS_DECISION, .class = DOCS_FOR_TEAM,
                          .author_kind = DOCS_BY_AGENT, .said = DOCS_CHANGED_KIND};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_OWNER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_OWNER_DECIDES);
    event.author_kind = DOCS_BY_OWNER;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_ALLOWED);
    event.kind = DOCS_PLAN;
    event.author_kind = DOCS_BY_AGENT;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_OWNER_DECIDES);
    event.document = 9;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_NOT_THERE);
}

static void t_only_an_owner_opens_a_closed_class(ctest_t *test) {
    docs_changed event = {.document = 1, .project = DOCSBOOK_PROJECT, .title_bytes = 4, .kind = DOCS_PLAN, .class = DOCS_FOR_OWNER,
                          .author_kind = DOCS_BY_AGENT, .said = DOCS_CHANGED_CLASS};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_ALLOWED);
    event.class = DOCS_FOR_TEAM;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_OWNER_DECIDES);
    event.author_kind = DOCS_BY_OWNER;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_line(docsbook_now(), 1)->class, DOCS_FOR_TEAM);
}

static void t_a_change_says_what_it_changes(ctest_t *test) {
    docs_changed event = {.document = 1, .project = DOCSBOOK_PROJECT, .title_bytes = 4, .kind = DOCS_PLAN, .class = DOCS_FOR_TEAM,
                          .author_kind = DOCS_BY_USER, .said = DOCS_CHANGED_ALL};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Plan"), DOCS_NOTHING_NEW);
    event.said = DOCS_CHANGED_PROJECT;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Area"), DOCS_FIELDS_CONTRADICT);
    event.said = DOCS_CHANGED_TITLE;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Area"), DOCS_ALLOWED);
    CHECK_EQ_MEM(test, docs_book_sheet(docsbook_now(), 1)->title, 4, "Area", 4);
    event.project = DOCSBOOK_PROJECT + 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Area"), DOCS_FIELDS_CONTRADICT);
    event.said = DOCS_CHANGED_PROJECT;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, "Area"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_line(docsbook_now(), 1)->project, DOCSBOOK_PROJECT + 1);
    event.title_bytes = 0;
    event.kind = DOCS_REPORT;
    event.said = DOCS_CHANGED_KIND;
    CHECK_EQ_I64(test, docsbook_put(&docs_changed_entry, &event, NULL), DOCS_FIELDS_CONTRADICT);
}

static void t_documents_count_up_from_one(ctest_t *test) {
    docs_opened event;
    (void)docsbook_open(0);
    event = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    event.document = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &event, "Plan"), DOCS_FIELDS_CONTRADICT);
    event.document = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &event, "Plan"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &event, "Plan"), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, 1);
}

CTEST_SUITE("docs_book_rules",
            {"r1_a_version_on_an_older_base_is_refused", t_r1_a_version_on_an_older_base_is_refused},
            {"r2_no_circle_of_two_or_five_documents", t_r2_no_circle_of_two_or_five_documents},
            {"a_draft_or_a_withdrawn_document_replaces_nothing", t_a_draft_or_a_withdrawn_document_replaces_nothing},
            {"r4_an_agent_cannot_replace_a_decision_of_an_owner", t_r4_an_agent_cannot_replace_a_decision_of_an_owner},
            {"r4_an_agent_cannot_write_into_a_decision_of_an_owner", t_r4_an_agent_cannot_write_into_a_decision_of_an_owner},
            {"the_mark_of_an_owner_never_goes_off", t_the_mark_of_an_owner_never_goes_off},
            {"an_owner_takes_over_a_current_decision", t_an_owner_takes_over_a_current_decision},
            {"nobody_else_sets_current_to_current", t_nobody_else_sets_current_to_current},
            {"only_the_ways_of_the_layout_are_open", t_only_the_ways_of_the_layout_are_open},
            {"what_was_replaced_comes_back_when_the_newer_one_is_withdrawn", t_what_was_replaced_comes_back_when_the_newer_one_is_withdrawn},
            {"a_state_that_was_not_there_before_changes_nothing", t_a_state_that_was_not_there_before_changes_nothing},
            {"a_replaced_or_withdrawn_document_takes_no_version", t_a_replaced_or_withdrawn_document_takes_no_version},
            {"an_agent_cannot_make_a_decision_with_the_mark_of_an_owner", t_an_agent_cannot_make_a_decision_with_the_mark_of_an_owner},
            {"only_an_owner_opens_a_closed_class", t_only_an_owner_opens_a_closed_class},
            {"a_change_says_what_it_changes", t_a_change_says_what_it_changes},
            {"documents_count_up_from_one", t_documents_count_up_from_one})
