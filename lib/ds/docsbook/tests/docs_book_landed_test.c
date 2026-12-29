#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { ITEM = 40, SETTLED = 600, TWO = 2 };

static uint32_t write_that_describes(uint8_t kind, uint32_t project, const char *folder) {
    uint32_t document = docsbook_write(kind, DOCS_BY_USER, "Till");
    docs_linked link = docsbook_folder(document, DOCS_MADE_BY_CALL, folder);
    link.target_project = project;
    if (docsbook_set(document, DOCS_CURRENT, DOCS_BY_USER) != DOCS_ALLOWED) return 0;
    return docsbook_put(&docs_linked_entry, &link, folder) == DOCS_ALLOWED ? document : 0;
}

static docs_answer land(uint32_t commit, const char *folder) {
    docs_folders_landed event = docsbook_landed(commit, 1, 1);
    while (folder[event.folders_bytes - 1] != 0) event.folders_bytes++;
    return docsbook_put(&docs_folders_landed_entry, &event, folder);
}

static docs_answer doubt(uint32_t document, uint16_t folder) {
    docs_doubted event = {.landed = docsbook_now()->last_landing.number, .document = document, .folder = folder};
    event.version = docs_book_line(docsbook_now(), document)->version;
    return docsbook_put(&docs_doubted_entry, &event, NULL);
}

static docs_answer confirm(uint32_t document, uint64_t seen) {
    docs_checked event = {.seen = seen, .document = document, .version = 1, .person = DOCSBOOK_PERSON, .author_kind = DOCS_BY_USER};
    return docsbook_put(&docs_checked_entry, &event, NULL);
}

static uint64_t doubt_of(uint32_t document) {
    return docs_book_sheet(docsbook_now(), document)->doubt;
}

static void t_a_landing_marks_what_lies_below_and_above(ctest_t *test) {
    static const char *const described[] = {"lib/till", "lib", "lib/till/paper", "lib/tilly", "docs"};
    static const uint16_t hits[] = {1, 1, 1, 0, 0};
    (void)docsbook_open(0);
    for (uint32_t index = 0; index < sizeof described / sizeof described[0]; index++) {
        CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, described[index]), index + 1);
    }
    CHECK_EQ_I64(test, land(1, "lib/till"), DOCS_ALLOWED);
    for (uint32_t index = 0; index < sizeof described / sizeof described[0]; index++) {
        CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), index + 1), hits[index]);
        CHECK_EQ_I64(test, doubt(index + 1, 1), hits[index] != 0 ? DOCS_ALLOWED : DOCS_NOT_HIT);
    }
}

static void t_the_place_of_the_folder_in_the_list_is_named(ctest_t *test) {
    static const char folders[] = "app\0lib/till\0lib";
    docs_folders_landed event = docsbook_landed(1, 3, sizeof folders);
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_RUNBOOK, DOCSBOOK_PROJECT, "lib/till"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_folders_landed_entry, &event, folders), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), TWO);
    CHECK_EQ_I64(test, doubt(1, 3), DOCS_NOT_HIT);
    CHECK_EQ_I64(test, doubt(1, TWO), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_sheet(docsbook_now(), 1)->doubt_folder, TWO);
    CHECK_EQ_I64(test, doubt(1, TWO), DOCS_NOTHING_NEW);
}

static void t_a_landing_at_the_top_marks_only_what_a_joined_landing_may(ctest_t *test) {
    docs_folders_landed event = docsbook_landed(1, 1, 1);
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, "lib/till"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_folders_landed_entry, &event, ""), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), 0);
    event.commit[0]++;
    event.joined = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_folders_landed_entry, &event, ""), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), 1);
}

static void t_a_folder_of_another_project_marks_nothing(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT + 1, "lib/till"), 1);
    CHECK_EQ_I64(test, land(1, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), 0);
    CHECK_EQ_I64(test, doubt(1, 1), DOCS_NOT_HIT);
}

static void t_only_a_current_design_or_runbook_is_marked(ctest_t *test) {
    (void)docsbook_open(0);
    for (uint8_t kind = DOCS_PLAN; kind <= DOCS_RUNBOOK; kind++) CHECK_EQ_U64(test, write_that_describes(kind, DOCSBOOK_PROJECT, "lib"), kind);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_ALLOWED);
    for (uint8_t kind = DOCS_PLAN; kind <= DOCS_RUNBOOK; kind++) {
        CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), kind), kind == DOCS_DESIGN || kind == DOCS_RUNBOOK ? 1 : 0);
    }
    CHECK_EQ_I64(test, docsbook_set(DOCS_DESIGN, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), DOCS_DESIGN), 0);
    CHECK_EQ_I64(test, doubt(DOCS_DESIGN, 1), DOCS_STATE_FORBIDS);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), DOCS_RUNBOOK + 1), 0);
}

static void t_the_work_of_the_design_itself_marks_nothing(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    docs_linked link = docsbook_folder(1, DOCS_MADE_BY_APPROVAL, "lib/till");
    docs_folders_landed event = docsbook_landed(1, 1, sizeof "lib/till");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_ALLOWED);
    event.item_number = ITEM;
    CHECK_EQ_I64(test, docsbook_put(&docs_folders_landed_entry, &event, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), 0);
    event.item_number++;
    event.commit[0]++;
    CHECK_EQ_I64(test, docsbook_put(&docs_folders_landed_entry, &event, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_hit(docsbook_now(), 1), 1);
}

static void t_a_confirmation_from_before_the_change_takes_nothing_away(ctest_t *test) {
    uint64_t seen;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, "lib"), 1);
    seen = docsbook_number();
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, doubt(1, 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, confirm(1, seen), DOCS_ALLOWED);
    CHECK(test, doubt_of(1) != 0);
    CHECK_EQ_I64(test, confirm(1, docsbook_number()), DOCS_ALLOWED);
    CHECK_EQ_U64(test, doubt_of(1), 0);
    CHECK_EQ_I64(test, confirm(TWO, 0), DOCS_NOT_THERE);
}

static void t_a_confirmation_from_before_the_second_change_neither(ctest_t *test) {
    uint64_t seen;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, "lib"), 1);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, doubt(1, 1), DOCS_ALLOWED);
    seen = docsbook_number();
    CHECK_EQ_I64(test, land(TWO, "docs"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_sheet(docsbook_now(), 1)->last_landed, seen - 1);
    CHECK_EQ_I64(test, land(3, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, confirm(1, seen), DOCS_ALLOWED);
    CHECK(test, doubt_of(1) != 0);
    CHECK_EQ_I64(test, confirm(1, 0), DOCS_ALLOWED);
    CHECK_EQ_U64(test, doubt_of(1), 0);
}

static void t_a_new_version_takes_the_doubt_away(ctest_t *test) {
    docs_version_set version;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, "lib"), 1);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, doubt(1, 1), DOCS_ALLOWED);
    version = docsbook_version(1, DOCS_BY_USER, ITEM);
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &version, NULL), DOCS_ALLOWED);
    CHECK_EQ_U64(test, doubt_of(1), 0);
    CHECK_EQ_I64(test, confirm(1, 0), DOCS_NEWER_VERSION);
}

static void t_a_landing_that_comes_twice_does_nothing(ctest_t *test) {
    docs_doubted old = {.landed = 1, .document = 1, .version = 1, .folder = 1};
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_NOTHING_NEW);
    for (uint32_t commit = TWO; commit <= DOCS_BOOK_COMMITS; commit++) CHECK_EQ_I64(test, land(commit, "docs"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, land(1, "lib"), DOCS_NOTHING_NEW);
    CHECK_EQ_U64(test, write_that_describes(DOCS_DESIGN, DOCSBOOK_PROJECT, "docs"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_doubted_entry, &old, NULL), DOCS_FIELDS_CONTRADICT);
    old.document = TWO;
    CHECK_EQ_I64(test, docsbook_put(&docs_doubted_entry, &old, NULL), DOCS_NOT_THERE);
    old.document = 1;
    old.version = TWO;
    CHECK_EQ_I64(test, docsbook_put(&docs_doubted_entry, &old, NULL), DOCS_NEWER_VERSION);
}

CTEST_SUITE("docs_book_landed",
            {"a_landing_marks_what_lies_below_and_above", t_a_landing_marks_what_lies_below_and_above},
            {"the_place_of_the_folder_in_the_list_is_named", t_the_place_of_the_folder_in_the_list_is_named},
            {"a_landing_at_the_top_marks_only_what_a_joined_landing_may", t_a_landing_at_the_top_marks_only_what_a_joined_landing_may},
            {"a_folder_of_another_project_marks_nothing", t_a_folder_of_another_project_marks_nothing},
            {"only_a_current_design_or_runbook_is_marked", t_only_a_current_design_or_runbook_is_marked},
            {"the_work_of_the_design_itself_marks_nothing", t_the_work_of_the_design_itself_marks_nothing},
            {"a_confirmation_from_before_the_change_takes_nothing_away", t_a_confirmation_from_before_the_change_takes_nothing_away},
            {"a_confirmation_from_before_the_second_change_neither", t_a_confirmation_from_before_the_second_change_neither},
            {"a_new_version_takes_the_doubt_away", t_a_new_version_takes_the_doubt_away},
            {"a_landing_that_comes_twice_does_nothing", t_a_landing_that_comes_twice_does_nothing})
