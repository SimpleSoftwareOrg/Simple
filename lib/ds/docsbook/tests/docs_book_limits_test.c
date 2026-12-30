#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum {
    SETTLED = 600,
    TWO = 2,
    LINKS_EACH = 4,
    LONG_TARGET = 512,
    NAMES = 16,
    AGREED = 1100,
    LEFT_IN_THE_LOG = 76,
    FEW = 3
};

static docs_answer link_name(uint32_t document, uint32_t count, uint16_t bytes) {
    static char target[LONG_TARGET];
    docs_linked event = {.document = document, .target_bytes = bytes, .person = DOCSBOOK_PERSON, .relation = DOCS_NAMES,
                         .target_kind = DOCS_TARGET_ADDRESS, .is_on = 1, .made_by = DOCS_MADE_BY_CALL, .author_kind = DOCS_BY_USER};
    memset(target, 'a', sizeof target);
    for (uint32_t place = 0; place < 5; place++) {
        target[place] = (char)('0' + count % 10);
        count /= 10;
    }
    return docsbook_put(&docs_linked_entry, &event, target);
}

static uint32_t fill(void) {
    uint32_t wrong = 0;
    for (uint32_t document = 1; document <= DOCS_BOOK_DOCUMENTS; document++) {
        if (docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan") != document) wrong++;
    }
    return wrong;
}

static void t_the_places_of_the_book_at_the_limit_and_one_above(ctest_t *test) {
    docs_opened opened;
    uint32_t table;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, fill(), 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.documents, DOCS_BOOK_DOCUMENTS);
    CHECK_EQ_U64(test, docs_book_fill(docsbook_now(), &table), 100);
    CHECK_EQ_U64(test, table, DOCS_TABLE_DOCUMENTS);
    opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "Plan"), DOCS_BOOK_IS_FULL);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "Plan"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.documents_end, DOCS_BOOK_DOCUMENTS);
}

static void t_the_links_at_the_limit_and_one_above(ctest_t *test) {
    uint32_t wrong = 0;
    uint32_t table;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, fill(), 0);
    for (uint32_t link = 0; link < DOCS_BOOK_LINKS; link++) {
        docs_linked event = {.document = 1 + link / LINKS_EACH, .target_number = 1 + link % LINKS_EACH, .person = DOCSBOOK_PERSON,
                             .relation = DOCS_ABOUT, .target_kind = DOCS_TARGET_ITEM, .is_on = 1, .made_by = DOCS_MADE_BY_CALL,
                             .author_kind = DOCS_BY_USER};
        if (docsbook_put(&docs_linked_entry, &event, NULL) != DOCS_ALLOWED) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_I64(test, link_name(1, 1, NAMES), DOCS_LINKS_ARE_FULL);
    CHECK_EQ_U64(test, docs_book_fill(docsbook_now(), &table), 100);
}

static void t_the_target_texts_at_the_limit_and_one_above(ctest_t *test) {
    const uint32_t each = LONG_TARGET + 8;
    const uint32_t most = DOCS_BOOK_TARGET_BYTES / each;
    uint32_t wrong = 0;
    uint32_t table;
    uint16_t rest = DOCS_BOOK_TARGET_BYTES % (LONG_TARGET + 8) - 8;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    for (uint32_t link = 0; link < most; link++) wrong += link_name(1, link, LONG_TARGET) == DOCS_ALLOWED ? 0 : 1;
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_I64(test, link_name(1, most, rest + 1), DOCS_TARGETS_ARE_FULL);
    CHECK_EQ_I64(test, link_name(1, most, rest), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.target_bytes, DOCS_BOOK_TARGET_BYTES);
    CHECK_EQ_U64(test, docs_book_fill(docsbook_now(), &table), 100);
    CHECK_EQ_U64(test, table, DOCS_TABLE_TARGETS);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    docsbook_day(DOCSBOOK_FIRST_DAY + DOCS_BOOK_STAYS_DAYS);
    CHECK_EQ_I64(test, docsbook_leave(1, false), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.target_bytes + docsbook_now()->counts.links, 0);
}

static bool open_and_leave(uint32_t document) {
    docs_opened opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    docs_version_set version;
    docsbook_day(DOCSBOOK_FIRST_DAY);
    if (docsbook_put(&docs_opened_entry, &opened, "Plan") != DOCS_ALLOWED) return false;
    version = docsbook_version(document, DOCS_BY_USER, document);
    if (docsbook_put(&docs_version_set_entry, &version, NULL) != DOCS_ALLOWED) return false;
    if (docsbook_set(document, DOCS_WITHDRAWN, DOCS_BY_USER) != DOCS_ALLOWED) return false;
    docsbook_day(DOCSBOOK_FIRST_DAY + DOCS_BOOK_STAYS_DAYS);
    return docsbook_leave(document, false) == DOCS_ALLOWED;
}

static void t_the_list_of_all_at_the_limit_and_one_above(ctest_t *test) {
    static docs_paper_agreed paper;
    docs_opened opened;
    uint32_t wrong = 0;
    uint32_t table;
    paper = docsbook_paper(DOCS_PAPER_DESIGN, 40, SETTLED, "till");
    (void)docsbook_open(0);
    for (uint32_t document = 1; document <= DOCS_BOOK_ALL; document++) wrong += open_and_leave(document) ? 0 : 1;
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, DOCS_BOOK_ALL);
    CHECK_EQ_U64(test, docs_book_fill(docsbook_now(), &table), 100);
    CHECK_EQ_U64(test, table, DOCS_TABLE_ALL);
    opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "Plan"), DOCS_LIST_IS_FULL);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 1);
}

static uint32_t agree_one(uint32_t count) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, 1 + count, SETTLED + count, "till");
    if (docsbook_put(&docs_paper_agreed_entry, &paper, "till") != DOCS_ALLOWED) return 1;
    if (count < DOCS_BOOK_WAITING) return docsbook_wait(DOCS_WAITS_FOR_ROOM) == DOCS_ALLOWED ? 0 : 1;
    if (docsbook_wait(DOCS_WAITS_FOR_ROOM) != DOCS_BOOK_IS_FULL) return 1;
    return docsbook_wait(DOCS_WAITS_IN_THE_LOG) == DOCS_ALLOWED ? 0 : 1;
}

static uint32_t let_one_in(uint32_t count) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY)};
    const docs_paper_row *row;
    if (docsbook_set(1 + count, DOCS_WITHDRAWN, DOCS_BY_USER) != DOCS_ALLOWED) return 1;
    if (!docs_book_leaver(docsbook_now(), &leavers) || leavers.next.document != 1 + count) return 1;
    if (docsbook_put(&docs_left_entry, &leavers.next, NULL) != DOCS_ALLOWED) return 1;
    row = docs_book_waits(docsbook_now(), 0);
    if (row == NULL || docsbook_take(row->number) != DOCS_ALLOWED) return 1;
    return docs_book_sheet(docsbook_now(), DOCS_BOOK_DOCUMENTS + 1 + count)->settled == SETTLED + count ? 0 : 1;
}

static void t_an_agreed_design_is_never_lost_when_the_book_is_full(ctest_t *test) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + 1000)};
    uint32_t wrong = 0;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, fill(), 0);
    CHECK(test, !docs_book_leaver(docsbook_now(), &leavers));
    for (uint32_t count = 0; count < AGREED; count++) wrong += agree_one(count);
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, DOCS_BOOK_WAITING);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting_in_the_log, LEFT_IN_THE_LOG);
    for (uint32_t count = 0; count < DOCS_BOOK_WAITING; count++) wrong += let_one_in(count);
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting + docsbook_now()->counts.waiting_for_room, 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, DOCS_BOOK_DOCUMENTS + DOCS_BOOK_WAITING);
}

static void t_a_paper_waits_only_when_it_has_to(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, 40, SETTLED, "till");
    (void)docsbook_open(1);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_IN_THE_LOG), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_FIELDS_CONTRADICT);
}

static uint32_t tell_a_log(void) {
    uint32_t wrong = 0;
    if (docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan") != 1) wrong++;
    if (docsbook_write(DOCS_DECISION, DOCS_BY_OWNER, "One log") != TWO) wrong++;
    if (docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER) != DOCS_ALLOWED) wrong++;
    if (docsbook_set(TWO, DOCS_CURRENT, DOCS_BY_OWNER) != DOCS_ALLOWED) wrong++;
    if (link_name(1, 1, NAMES) != DOCS_ALLOWED) wrong++;
    if (docsbook_replace(1, TWO, DOCS_BY_USER) != DOCS_ALLOWED) wrong++;
    if (link_name(TWO, TWO, NAMES) != DOCS_ALLOWED) wrong++;
    return wrong;
}

static void t_a_raised_limit_reads_an_older_state(ctest_t *test) {
    docs_book *book = docsbook_open(0);
    docs_book *large = docsbook_second();
    CHECK_EQ_U64(test, tell_a_log(), 0);
    memcpy(large, book, sizeof *book);
    (void)docsbook_open(TWO);
    book->limits.links = TWO;
    CHECK_EQ_U64(test, tell_a_log(), 0);
    CHECK_EQ_I64(test, link_name(TWO, FEW, NAMES), DOCS_LINKS_ARE_FULL);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 0);
    book->limits = (docs_limits){0};
    book->counts.passed_over = 0;
    CHECK(test, memcmp(large, book, sizeof *book) == 0);
    CHECK_EQ_I64(test, link_name(TWO, FEW, NAMES), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), FEW);
}

CTEST_SUITE("docs_book_limits",
            {"the_places_of_the_book_at_the_limit_and_one_above", t_the_places_of_the_book_at_the_limit_and_one_above},
            {"the_links_at_the_limit_and_one_above", t_the_links_at_the_limit_and_one_above},
            {"the_target_texts_at_the_limit_and_one_above", t_the_target_texts_at_the_limit_and_one_above},
            {"the_list_of_all_at_the_limit_and_one_above", t_the_list_of_all_at_the_limit_and_one_above},
            {"an_agreed_design_is_never_lost_when_the_book_is_full", t_an_agreed_design_is_never_lost_when_the_book_is_full},
            {"a_paper_waits_only_when_it_has_to", t_a_paper_waits_only_when_it_has_to},
            {"a_raised_limit_reads_an_older_state", t_a_raised_limit_reads_an_older_state})
