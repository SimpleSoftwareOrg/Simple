#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { ITEM = 40, SETTLED = 600, NINE = 9, LONG_REASON = 250, SHORT_REASON = 77, REASONS = 4300, TWO = 2, STAYS = DOCS_BOOK_STAYS_DAYS };

static docs_answer put_text(uint32_t document, uint8_t author_kind, uint64_t text) {
    docs_version_set version = docsbook_version(document, author_kind, text);
    return docsbook_put(&docs_version_set_entry, &version, NULL);
}

static docs_answer want_version(uint32_t document, uint32_t version, uint64_t text, uint32_t bytes) {
    docs_version_wanted event = {.call = 1, .document = document, .version = version, .bytes = bytes};
    docsbook_digest(event.digest, text);
    return docsbook_put(&docs_version_wanted_entry, &event, NULL);
}

static docs_answer rename_it(uint32_t document, uint8_t kind, uint8_t author_kind) {
    docs_changed event = {.document = document, .project = DOCSBOOK_PROJECT, .kind = kind, .class = DOCS_FOR_TEAM, .author_kind = author_kind,
                          .said = DOCS_CHANGED_KIND};
    return docsbook_put(&docs_changed_entry, &event, NULL);
}

static uint32_t write_one_that_left(uint8_t kind, uint8_t author_kind) {
    uint32_t document = docsbook_write(kind, author_kind, "Old");
    uint32_t newer = docsbook_write(kind, author_kind, "New");
    if (docsbook_set(document, DOCS_CURRENT, author_kind) != DOCS_ALLOWED || docsbook_set(newer, DOCS_CURRENT, author_kind) != DOCS_ALLOWED) return 0;
    if (docsbook_replace(document, newer, author_kind) != DOCS_ALLOWED) return 0;
    docsbook_day(DOCSBOOK_FIRST_DAY + STAYS);
    return docsbook_leave(document, false) == DOCS_ALLOWED ? document : 0;
}

static void t_what_a_document_that_has_left_still_takes(ctest_t *test) {
    docs_linked link = docsbook_folder(1, DOCS_MADE_BY_CALL, "lib/till");
    docs_checked checked = {.document = 1, .version = 1, .author_kind = DOCS_BY_USER};
    docs_doubted doubted = {.landed = 1, .document = 1, .version = 1, .folder = 1};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_one_that_left(DOCS_PLAN, DOCS_BY_USER), 1);
    CHECK(test, docs_book_sheet(docsbook_now(), 1) == NULL && docs_book_slot(docsbook_now(), 1) == NULL);
    CHECK(test, docs_book_line(docsbook_now(), 1) != NULL);
    CHECK_EQ_I64(test, put_text(1, DOCS_BY_USER, NINE), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, docsbook_put(&docs_checked_entry, &checked, NULL), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, docsbook_put(&docs_doubted_entry, &doubted, NULL), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, docsbook_leave(1, false), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, want_version(1, 1, 1, 0), DOCS_ALLOWED);
    CHECK_EQ_I64(test, want_version(1, 1, 1, DOCSBOOK_TEXT_BYTES), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_I64(test, want_version(1, 1, TWO, 0), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_I64(test, rename_it(1, DOCS_REPORT, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_line(docsbook_now(), 1)->kind, DOCS_REPORT);
    CHECK_EQ_I64(test, docsbook_set(TWO, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_line(docsbook_now(), 1)->state, DOCS_CURRENT);
}

static void t_r4_holds_for_a_decision_that_has_left(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_one_that_left(DOCS_DECISION, DOCS_BY_OWNER), 1);
    CHECK_EQ_I64(test, docsbook_set(TWO, DOCS_WITHDRAWN, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_AGENT), DOCS_OWNER_DECIDES);
    CHECK_EQ_I64(test, rename_it(1, DOCS_PLAN, DOCS_BY_AGENT), DOCS_OWNER_DECIDES);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_AGENT), DOCS_OWNER_DECIDES);
}

static void t_r2_holds_over_a_document_that_has_left(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, write_one_that_left(DOCS_PLAN, DOCS_BY_USER), 1);
    CHECK_EQ_I64(test, docsbook_replace(TWO, 1, DOCS_BY_USER), DOCS_CIRCLE);
}

static void t_an_answer_without_an_item_leaves_after_seven_days(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DECISION, 0, SETTLED, "Mails");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, DOCS_LEFT_DECISION);
    docsbook_day(DOCSBOOK_FIRST_DAY + STAYS - 1);
    CHECK_EQ_I64(test, docsbook_leave(1, false), DOCS_TOO_EARLY);
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_TOO_EARLY);
    docsbook_day(DOCSBOOK_FIRST_DAY + STAYS);
    CHECK_EQ_I64(test, docsbook_leave(1, false), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.documents, 0);
}

static void t_a_decision_typed_without_an_item_stays(ctest_t *test) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + 1000)};
    (void)docsbook_open(1);
    CHECK_EQ_U64(test, docsbook_write(DOCS_DECISION, DOCS_BY_USER, "One log"), 1);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER), DOCS_ALLOWED);
    docsbook_day(DOCSBOOK_FIRST_DAY + 1000);
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_NO_REASON);
    CHECK(test, !docs_book_leaver(docsbook_now(), &leavers));
    CHECK_EQ_I64(test, docsbook_leave(TWO, true), DOCS_NOT_THERE);
}

static void t_a_design_leaves_when_its_work_is_closed_and_it_describes_nothing(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    docs_linked link = docsbook_folder(1, DOCS_MADE_BY_CALL, "lib/till");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, 0);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, 0);
    link.is_on = 0;
    docsbook_day(DOCSBOOK_FIRST_DAY + 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, DOCS_LEFT_DESIGN);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_us, docsbook_time(DOCSBOOK_FIRST_DAY));
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, DOCS_LEFT_WITHDRAWN);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_us, docsbook_time(DOCSBOOK_FIRST_DAY + 1));
}

static void t_without_a_time_a_document_leaves_only_for_a_place(ctest_t *test) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + 1000)};
    (void)docsbook_open(TWO);
    docsbook_day(-1);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_us, DOCS_TIME_NOT_KNOWN);
    docsbook_day(DOCSBOOK_FIRST_DAY + 1000);
    CHECK(test, !docs_book_leaver(docsbook_now(), &leavers));
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_TOO_EARLY);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), TWO);
    CHECK(test, docs_book_leaver(docsbook_now(), &leavers));
    CHECK_EQ_U64(test, leavers.next.document, 1);
    CHECK_EQ_I64(test, leavers.next.since_us, DOCS_TIME_NOT_KNOWN);
    CHECK_EQ_I64(test, leavers.next.early, 1);
    CHECK(test, !docs_book_leaver(docsbook_now(), &leavers));
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_ALLOWED);
}

static void t_the_leavers_come_in_order(ctest_t *test) {
    static const int64_t days[] = {3, 1, -1, 1, 20};
    static const uint32_t order[] = {2, 4, 1};
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + 20)};
    (void)docsbook_open(0);
    for (uint32_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), index + 1);
        docsbook_day(days[index] < 0 ? -1 : DOCSBOOK_FIRST_DAY + days[index]);
        CHECK_EQ_I64(test, docsbook_set(index + 1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    }
    for (uint32_t index = 0; index < sizeof order / sizeof order[0]; index++) {
        CHECK(test, docs_book_leaver(docsbook_now(), &leavers));
        CHECK_EQ_U64(test, leavers.next.document, order[index]);
        CHECK_EQ_I64(test, leavers.next.early, 0);
        CHECK(test, docsbook_ask(&docs_left_entry, &leavers.next, NULL) == DOCS_ALLOWED);
    }
    CHECK(test, !docs_book_leaver(docsbook_now(), &leavers));
    CHECK_EQ_U64(test, leavers.named, 3);
}

static void t_a_place_that_is_used_again_is_empty(ctest_t *test) {
    docs_linked link = docsbook_folder(1, DOCS_MADE_BY_CALL, "lib/till");
    (void)docsbook_open(0);
    for (uint32_t document = 1; document <= TWO; document++) {
        CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), document);
        link.document = document;
        CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_ALLOWED);
        CHECK_EQ_I64(test, docsbook_set(document, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    }
    docsbook_day(DOCSBOOK_FIRST_DAY + STAYS);
    for (uint32_t document = 1; document <= TWO; document++) CHECK_EQ_I64(test, docsbook_leave(document, false), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.links, 0);
    for (uint32_t document = TWO + 1; document <= TWO + TWO; document++) {
        CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), document);
        CHECK(test, docs_book_next_link(docsbook_now(), document, NULL) == NULL);
        CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), document)->leaves_why, 0);
        link.document = document;
        CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &link, "lib/till"), DOCS_ALLOWED);
    }
    CHECK_EQ_U64(test, docsbook_now()->counts.documents_end, TWO);
    CHECK_EQ_U64(test, docsbook_now()->counts.links_end, TWO);
}

static void t_a_document_with_9_versions_shows_8(ctest_t *test) {
    const docs_book *book = docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    for (uint32_t version = TWO; version <= NINE; version++) CHECK_EQ_I64(test, put_text(1, DOCS_BY_USER, 100 + version), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_line(book, 1)->version, NINE);
    CHECK(test, docs_book_version(book, 1, 1) == NULL);
    CHECK(test, docs_book_version(book, 1, 0) == NULL && docs_book_version(book, 1, NINE + 1) == NULL);
    for (uint32_t version = TWO; version <= NINE; version++) {
        const docs_version_row *row = docs_book_version(book, 1, version);
        CHECK(test, row != NULL && row->digest[0] == 100 + version);
    }
    CHECK_EQ_I64(test, want_version(1, 1, 1, DOCSBOOK_TEXT_BYTES), DOCS_HAS_LEFT);
    CHECK_EQ_I64(test, want_version(1, TWO, 102, DOCSBOOK_TEXT_BYTES), DOCS_ALLOWED);
    CHECK_EQ_I64(test, want_version(1, TWO, 102, 0), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_I64(test, want_version(1, NINE + 1, 102, 0), DOCS_NOT_THERE);
}

static void t_an_older_version_is_brought_back_as_a_new_one(ctest_t *test) {
    docs_version_set event;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    for (uint32_t version = TWO; version <= NINE; version++) CHECK_EQ_I64(test, put_text(1, DOCS_BY_USER, 100 + version), DOCS_ALLOWED);
    event = docsbook_version(1, DOCS_BY_USER, 1);
    event.brought_back = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &event, NULL), DOCS_HAS_LEFT);
    event.brought_back = TWO;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &event, NULL), DOCS_FIELDS_CONTRADICT);
    docsbook_digest(event.digest, 100 + TWO);
    event.bytes++;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &event, NULL), DOCS_FIELDS_CONTRADICT);
    event.bytes--;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &event, NULL), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_version(docsbook_now(), 1, NINE + 1)->brought_back, TWO);
}

static docs_reason_is reason_of(uint32_t version, ev_bytes *text) {
    const docs_version_row *row = docs_book_version(docsbook_now(), 1 + version / DOCS_BOOK_VERSIONS, 1 + version % DOCS_BOOK_VERSIONS);
    return docs_book_reason(docsbook_now(), &row->why, text);
}

static void t_a_full_pool_drops_the_oldest_reason_and_says_so(ctest_t *test) {
    static char why[LONG_REASON + 1];
    ev_bytes text;
    uint32_t held = 0;
    (void)docsbook_open(0);
    for (uint32_t count = 0; count < REASONS; count++) {
        docs_opened opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
        docs_version_set version;
        if (count % DOCS_BOOK_VERSIONS == 0) CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "Plan"), DOCS_ALLOWED);
        version = docsbook_version(1 + count / DOCS_BOOK_VERSIONS, DOCS_BY_USER, count + 1);
        version.why_bytes = count == 0 ? SHORT_REASON : LONG_REASON;
        memset(why, 'a' + (int)(count % 26), LONG_REASON);
        CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &version, why), DOCS_ALLOWED);
    }
    CHECK_EQ_I64(test, reason_of(0, &text), DOCS_REASON_IN_THE_LOG);
    CHECK_EQ_U64(test, text.len, 0);
    for (uint32_t count = 0; count < REASONS; count++) {
        if (reason_of(count, &text) != DOCS_REASON_HERE) continue;
        CHECK(test, text.len == LONG_REASON && text.bytes[0] == 'a' + count % 26 && text.bytes[LONG_REASON - 1] == 'a' + count % 26);
        held++;
    }
    CHECK_EQ_U64(test, held, (DOCS_BOOK_REASON_BYTES - LONG_REASON + 1) / LONG_REASON);
    CHECK_EQ_I64(test, reason_of(REASONS - 1, &text), DOCS_REASON_HERE);
    CHECK_EQ_I64(test, docs_book_reason(docsbook_now(), &(docs_words){0}, &text), DOCS_REASON_NONE);
}

CTEST_SUITE("docs_book_leave",
            {"what_a_document_that_has_left_still_takes", t_what_a_document_that_has_left_still_takes},
            {"r4_holds_for_a_decision_that_has_left", t_r4_holds_for_a_decision_that_has_left},
            {"r2_holds_over_a_document_that_has_left", t_r2_holds_over_a_document_that_has_left},
            {"an_answer_without_an_item_leaves_after_seven_days", t_an_answer_without_an_item_leaves_after_seven_days},
            {"a_decision_typed_without_an_item_stays", t_a_decision_typed_without_an_item_stays},
            {"a_design_leaves_when_its_work_is_closed_and_it_describes_nothing", t_a_design_leaves_when_its_work_is_closed_and_it_describes_nothing},
            {"without_a_time_a_document_leaves_only_for_a_place", t_without_a_time_a_document_leaves_only_for_a_place},
            {"the_leavers_come_in_order", t_the_leavers_come_in_order},
            {"a_place_that_is_used_again_is_empty", t_a_place_that_is_used_again_is_empty},
            {"a_document_with_9_versions_shows_8", t_a_document_with_9_versions_shows_8},
            {"an_older_version_is_brought_back_as_a_new_one", t_an_older_version_is_brought_back_as_a_new_one},
            {"a_full_pool_drops_the_oldest_reason_and_says_so", t_a_full_pool_drops_the_oldest_reason_and_says_so})
