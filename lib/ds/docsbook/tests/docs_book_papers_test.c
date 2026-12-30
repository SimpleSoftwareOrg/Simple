#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { ITEM = 40, OTHER_ITEM = 41, SETTLED = 600, ASK = 599 };

static const docs_line *line_of(uint32_t document) {
    return docs_book_line(docsbook_now(), document);
}

static docs_paper_agreed answer_paper(uint64_t settled, uint8_t how, uint8_t author_kind) {
    return docsbook_answer(ASK, settled, how, author_kind);
}

static void t_the_cause_of_a_state_is_the_way_it_was_agreed(ctest_t *test) {
    static const uint8_t authors[] = {DOCS_BY_USER, DOCS_BY_USER, DOCS_BY_PROGRAM, DOCS_BY_PROGRAM, DOCS_BY_AGENT};
    for (uint8_t how = DOCS_HOW_APPROVED; how <= DOCS_HOW_AGENT; how++) {
        for (uint8_t cause = DOCS_CAUSE_APPROVED; cause <= DOCS_CAUSE_AGENT; cause++) {
            docs_paper_agreed paper = answer_paper(SETTLED, how, authors[how - 1]);
            docs_state_set state;
            (void)docsbook_open(0);
            CHECK_EQ_I64(test, docsbook_hand_over(&paper, "Mails"), DOCS_ALLOWED);
            CHECK_EQ_I64(test, line_of(1)->state, DOCS_CURRENT);
            state = docsbook_state(1, DOCS_WITHDRAWN, DOCS_BY_AGENT);
            state.settled = SETTLED;
            state.cause = cause;
            CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), cause == how + 1 ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT);
        }
    }
}

static void t_a_cause_needs_a_paper_that_was_settled(ctest_t *test) {
    docs_state_set state;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    state = docsbook_state(1, DOCS_CURRENT, DOCS_BY_AGENT);
    state.cause = DOCS_CAUSE_AGENT;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), DOCS_FIELDS_CONTRADICT);
    state.settled = SETTLED;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), DOCS_FIELDS_CONTRADICT);
}

static void t_silence_is_not_the_owner(ctest_t *test) {
    docs_paper_agreed paper = answer_paper(SETTLED, DOCS_HOW_SILENCE, DOCS_BY_PROGRAM);
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "Mails"), DOCS_ALLOWED);
    CHECK(test, !docs_line_has_mark(line_of(1)));
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_AGENT), DOCS_ALLOWED);
}

static void t_a_later_answer_replaces_the_first_one(ctest_t *test) {
    docs_paper_agreed first = answer_paper(SETTLED, DOCS_HOW_SILENCE, DOCS_BY_PROGRAM);
    docs_paper_agreed later = answer_paper(SETTLED + 9, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_state_set state;
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&first, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 1);
    docsbook_day(DOCSBOOK_FIRST_DAY + DOCS_BOOK_STAYS_DAYS);
    CHECK_EQ_I64(test, docsbook_leave(1, false), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 1);
    CHECK_EQ_I64(test, docsbook_hand_over(&later, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
    state = docsbook_state(1, DOCS_REPLACED, DOCS_BY_OWNER);
    state.by_document = 2;
    state.settled = later.settled;
    state.cause = DOCS_CAUSE_PERSON;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), DOCS_ALLOWED);
    CHECK_EQ_U64(test, line_of(1)->by_document, 2);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK + 1), 0);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), 0), 0);
}

static void t_an_answer_of_an_owner_is_not_replaced_by_somebody_else(ctest_t *test) {
    docs_paper_agreed first = answer_paper(SETTLED, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_paper_agreed later = answer_paper(SETTLED + 9, DOCS_HOW_PERSON, DOCS_BY_USER);
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&first, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_hand_over(&later, "Mails"), DOCS_OWNER_DECIDES);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, 1);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_OWNER), DOCS_ALLOWED);
    later.settled++;
    CHECK_EQ_I64(test, docsbook_hand_over(&later, "Mails"), DOCS_ALLOWED);
}

static void t_an_older_answer_of_another_item_is_no_repeat(ctest_t *test) {
    docs_paper_agreed newer = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED + 50, "till");
    docs_paper_agreed older = docsbook_paper(DOCS_PAPER_DESIGN, OTHER_ITEM, SETTLED, "door");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&newer, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_hand_over(&older, "door"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, 2);
}

static void t_a_paper_that_comes_twice_does_nothing(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    docs_paper_agreed answer = answer_paper(SETTLED + 1, DOCS_HOW_PERSON, DOCS_BY_USER);
    (void)docsbook_open(0);
    paper.papers = 3;
    paper.place = 2;
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_NOTHING_NEW);
    paper.place = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_NOTHING_NEW);
    paper.place = 3;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    paper.settled--;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_NOTHING_NEW);
    paper.item.epoch = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_hand_over(&answer, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &answer, "Mails"), DOCS_NOTHING_NEW);
    answer = docsbook_paper(DOCS_PAPER_DECISION, OTHER_ITEM, SETTLED, "Mails");
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &answer, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &answer, "Mails"), DOCS_NOTHING_NEW);
}

static docs_answer agree_item(uint64_t item) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, item, SETTLED + item, "till");
    return docsbook_put(&docs_paper_agreed_entry, &paper, "till");
}

static docs_answer agree_ask(uint64_t ask) {
    docs_paper_agreed paper = answer_paper(SETTLED + ask, DOCS_HOW_PERSON, DOCS_BY_USER);
    paper.ask = ask;
    return docsbook_put(&docs_paper_agreed_entry, &paper, "Mails");
}

static void t_the_last_4096_hand_overs_are_known(ctest_t *test) {
    uint32_t wrong = 0;
    (void)docsbook_open(0);
    for (uint32_t count = 1; count <= DOCS_BOOK_HANDED; count++) wrong += agree_item(count) == DOCS_ALLOWED && agree_ask(count) == DOCS_ALLOWED ? 0 : 1;
    for (uint32_t count = 1; count <= DOCS_BOOK_HANDED; count++) wrong += agree_item(count) == DOCS_NOTHING_NEW && agree_ask(count) == DOCS_NOTHING_NEW ? 0 : 1;
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_I64(test, agree_item(1 + DOCS_BOOK_HANDED), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(1 + DOCS_BOOK_HANDED), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_item(ITEM + DOCS_BOOK_HANDED), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(ITEM), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_item(3), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(DOCS_BOOK_ANSWERS + 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(3), DOCS_NOTHING_NEW);
}

static void t_a_closing_reaches_a_paper_that_waits(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    const docs_paper_row *row;
    uint64_t agreed;
    (void)docsbook_open(1);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    agreed = docsbook_number();
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_ALLOWED);
    docsbook_day(DOCSBOOK_FIRST_DAY + 1);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    docsbook_day(DOCSBOOK_FIRST_DAY + 2);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    row = docs_book_waits(docsbook_now(), 0);
    CHECK(test, row != NULL && row->closed_how == DOCS_CLOSED_APPROVED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_leave(1, true), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(agreed), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 0);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 2)->leaves_us, docsbook_time(DOCSBOOK_FIRST_DAY + 1));
    CHECK_EQ_I64(test, docs_book_sheet(docsbook_now(), 2)->closed_how, DOCS_CLOSED_APPROVED);
}

static void t_the_first_closing_counts(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    docsbook_day(DOCSBOOK_FIRST_DAY + 2);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_us, docsbook_time(DOCSBOOK_FIRST_DAY));
}

static int64_t written_after_waiting(int64_t agreed_us, int64_t agreed_day) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    uint64_t agreed;
    (void)docsbook_open(1);
    if (docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan") != 1 || docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER) != DOCS_ALLOWED) return 0;
    docsbook_day(agreed_day);
    paper.agreed_us = agreed_us;
    if (docsbook_put(&docs_paper_agreed_entry, &paper, "till") != DOCS_ALLOWED) return 0;
    agreed = docsbook_number();
    if (docsbook_wait(DOCS_WAITS_FOR_ROOM) != DOCS_ALLOWED || docsbook_leave(1, true) != DOCS_ALLOWED) return 0;
    docsbook_day(DOCSBOOK_FIRST_DAY + 9);
    return docsbook_take(agreed) == DOCS_ALLOWED ? docs_book_version(docsbook_now(), 2, 1)->written_us : 0;
}

static void t_the_day_of_an_agreed_text_is_the_day_of_the_answer(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    CHECK_EQ_I64(test, written_after_waiting(0, DOCSBOOK_FIRST_DAY + 3), docsbook_time(DOCSBOOK_FIRST_DAY + 3));
    CHECK_EQ_I64(test, written_after_waiting(docsbook_time(20), DOCSBOOK_FIRST_DAY + 3), docsbook_time(20));
    CHECK_EQ_I64(test, written_after_waiting(0, -1), DOCS_TIME_NOT_KNOWN);
    CHECK_EQ_I64(test, written_after_waiting(DOCS_TIME_NOT_KNOWN, DOCSBOOK_FIRST_DAY), DOCS_TIME_NOT_KNOWN);
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_version(docsbook_now(), 1, 1)->written_us, docsbook_time(DOCSBOOK_FIRST_DAY));
}

static void t_a_paper_agreed_before_the_clock_was_set_back_comes_in(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    (void)docsbook_open(0);
    paper.agreed_us = docsbook_time(DOCSBOOK_FIRST_DAY + 30);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_version(docsbook_now(), 1, 1)->written_us, docsbook_time(DOCSBOOK_FIRST_DAY));
}

static void t_an_approval_of_a_caller_nobody_knows_comes_in(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    paper.author_kind = DOCS_BY_AGENT;
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK(test, !docs_line_has_mark(line_of(1)));
}

static void t_two_questions_with_the_same_words_are_two_documents(ctest_t *test) {
    docs_paper_agreed first = docsbook_paper(DOCS_PAPER_DECISION, ITEM, SETTLED, "Which one");
    docs_paper_agreed other = docsbook_paper(DOCS_PAPER_DECISION, ITEM, SETTLED + 9, "Which one");
    (void)docsbook_open(0);
    memcpy(other.digest, first.digest, sizeof other.digest);
    CHECK_EQ_I64(test, docsbook_hand_over(&first, "Which one"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_hand_over(&other, "Which one"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_sheet(docsbook_now(), 1)->ask, SETTLED - 1);
    CHECK_EQ_U64(test, docs_book_sheet(docsbook_now(), 2)->ask, SETTLED + 8);
}

static docs_version_set next_text(const docs_paper_agreed *paper, uint32_t document) {
    docs_version_set event = docsbook_version(document, paper->author_kind, paper->settled);
    event.call = 0;
    event.agreed = docsbook_number();
    event.settled = paper->settled;
    event.item = paper->item;
    event.item_number = paper->item_number;
    event.how = paper->how;
    event.origin = paper->origin;
    return event;
}

static bool write_design_by_call(void) {
    docs_opened opened = docsbook_opened(DOCS_DESIGN, DOCS_BY_USER, "till");
    docs_version_set text;
    opened.item_number = ITEM;
    if (docsbook_put(&docs_opened_entry, &opened, "till") != DOCS_ALLOWED) return false;
    text = docsbook_version(1, DOCS_BY_USER, 5);
    text.item_number = ITEM;
    return docsbook_put(&docs_version_set_entry, &text, NULL) == DOCS_ALLOWED;
}

static void t_a_design_that_was_written_down_takes_the_agreed_text(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    docs_version_set text;
    (void)docsbook_open(0);
    CHECK(test, write_design_by_call());
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_SAME_TEXT);
    paper.settled++;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    text = next_text(&paper, 1);
    memcpy(text.digest, paper.digest, sizeof text.digest);
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &text, NULL), DOCS_ALLOWED);
    CHECK_EQ_U64(test, line_of(1)->version, 2);
    CHECK_EQ_U64(test, docs_book_slot(docsbook_now(), 1)->home.item.seq, ITEM);
}

static void t_a_design_that_was_written_down_already_is_set_current(ctest_t *test) {
    static docs_paper_agreed paper;
    docs_state_set state;
    paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    (void)docsbook_open(0);
    CHECK(test, write_design_by_call());
    docsbook_digest(paper.digest, 5);
    paper.author_kind = DOCS_BY_OWNER;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    state = docsbook_state(1, DOCS_CURRENT, DOCS_BY_OWNER);
    state.settled = SETTLED;
    state.cause = DOCS_CAUSE_SILENCE;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), DOCS_FIELDS_CONTRADICT);
    state.cause = DOCS_CAUSE_APPROVED;
    CHECK_EQ_I64(test, docsbook_put(&docs_state_set_entry, &state, NULL), DOCS_ALLOWED);
    CHECK(test, line_of(1)->state == DOCS_CURRENT && docs_line_has_mark(line_of(1)));
}

static void t_a_text_that_was_withdrawn_is_agreed_again_and_holds(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_WITHDRAWN, DOCS_BY_USER), DOCS_ALLOWED);
    paper.settled++;
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, line_of(2)->state, DOCS_CURRENT);
    CHECK_EQ_I64(test, line_of(1)->state, DOCS_WITHDRAWN);
}

static docs_opened opened_by(const docs_paper_agreed *paper) {
    docs_opened opened = docsbook_opened(DOCS_DECISION, DOCS_BY_USER, "till");
    opened.item = paper->item;
    opened.item_number = paper->item_number;
    opened.ask = paper->ask;
    opened.agreed = 1;
    return opened;
}

static void t_a_document_that_is_not_the_paper_is_refused(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DECISION, ITEM, SETTLED, "till");
    docs_opened opened;
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    opened = opened_by(&paper);
    opened.agreed = 2;
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &opened, "till"), DOCS_FIELDS_CONTRADICT);
    opened.agreed = 1;
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &opened, "tool"), DOCS_FIELDS_CONTRADICT);
    opened.author_kind = DOCS_BY_OWNER;
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &opened, "till"), DOCS_FIELDS_CONTRADICT);
    opened.author_kind = DOCS_BY_USER;
    opened.kind = DOCS_DESIGN;
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &opened, "till"), DOCS_FIELDS_CONTRADICT);
    opened.kind = DOCS_DECISION;
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "till"), DOCS_ALLOWED);
}

static docs_answer open_by(const docs_paper_agreed *paper, uint32_t document) {
    docs_opened opened = opened_by(paper);
    opened.document = document;
    return docsbook_put(&docs_opened_entry, &opened, "till");
}

static void t_a_text_that_is_not_the_paper_is_refused(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DECISION, ITEM, SETTLED, "till");
    docs_version_set text;
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, open_by(&paper, 1), DOCS_ALLOWED);
    text = next_text(&paper, 1);
    text.agreed = 1;
    text.origin--;
    CHECK_EQ_I64(test, docsbook_ask(&docs_version_set_entry, &text, NULL), DOCS_FIELDS_CONTRADICT);
    text.origin++;
    text.author_kind = DOCS_BY_OWNER;
    CHECK_EQ_I64(test, docsbook_ask(&docs_version_set_entry, &text, NULL), DOCS_FIELDS_CONTRADICT);
    text.author_kind = DOCS_BY_USER;
    text.written_us = DOCS_TIME_NOT_KNOWN;
    CHECK_EQ_I64(test, docsbook_ask(&docs_version_set_entry, &text, NULL), DOCS_FIELDS_CONTRADICT);
    text.written_us = 0;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &text, NULL), DOCS_ALLOWED);
    CHECK_EQ_I64(test, open_by(&paper, 2), DOCS_FIELDS_CONTRADICT);
}

static void t_a_version_is_never_better_than_its_base(ctest_t *test) {
    docs_version_set text;
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    text = docsbook_version(1, DOCS_BY_OWNER, 8);
    text.origin = DOCS_FROM_OWNER;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &text, NULL), DOCS_FIELDS_CONTRADICT);
    text.origin = DOCS_FROM_FOREIGN;
    CHECK_EQ_I64(test, docsbook_put(&docs_version_set_entry, &text, NULL), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_line_origin(line_of(1)), DOCS_FROM_FOREIGN);
}

static void t_a_text_that_is_there_ends_its_paper(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM, SETTLED, "till");
    docs_refused event = {.about = 1, .document = 1, .newest = 1, .reason = DOCS_REFUSED_SAME_TEXT, .what = DOCS_WHAT_PAPER, .version = 1};
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "till"), DOCS_ALLOWED);
    paper.settled++;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    event.about = docsbook_number();
    event.newest = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_refused_entry, &event, NULL), DOCS_FIELDS_CONTRADICT);
    event.newest = 1;
    event.document = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_refused_entry, &event, NULL), DOCS_NOT_THERE);
    CHECK(test, docsbook_now()->last_paper.open != 0);
    event.document = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_refused_entry, &event, NULL), DOCS_ALLOWED);
    CHECK(test, docsbook_now()->last_paper.open == 0);
    paper.settled++;
    paper.digest[0]++;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "till"), DOCS_ALLOWED);
    event.about = docsbook_number();
    CHECK_EQ_I64(test, docsbook_put(&docs_refused_entry, &event, NULL), DOCS_FIELDS_CONTRADICT);
}

CTEST_SUITE("docs_book_papers",
            {"the_cause_of_a_state_is_the_way_it_was_agreed", t_the_cause_of_a_state_is_the_way_it_was_agreed},
            {"a_cause_needs_a_paper_that_was_settled", t_a_cause_needs_a_paper_that_was_settled},
            {"silence_is_not_the_owner", t_silence_is_not_the_owner},
            {"a_later_answer_replaces_the_first_one", t_a_later_answer_replaces_the_first_one},
            {"an_answer_of_an_owner_is_not_replaced_by_somebody_else", t_an_answer_of_an_owner_is_not_replaced_by_somebody_else},
            {"an_older_answer_of_another_item_is_no_repeat", t_an_older_answer_of_another_item_is_no_repeat},
            {"a_paper_that_comes_twice_does_nothing", t_a_paper_that_comes_twice_does_nothing},
            {"the_last_4096_hand_overs_are_known", t_the_last_4096_hand_overs_are_known},
            {"a_closing_reaches_a_paper_that_waits", t_a_closing_reaches_a_paper_that_waits},
            {"the_first_closing_counts", t_the_first_closing_counts},
            {"the_day_of_an_agreed_text_is_the_day_of_the_answer", t_the_day_of_an_agreed_text_is_the_day_of_the_answer},
            {"a_paper_agreed_before_the_clock_was_set_back_comes_in", t_a_paper_agreed_before_the_clock_was_set_back_comes_in},
            {"an_approval_of_a_caller_nobody_knows_comes_in", t_an_approval_of_a_caller_nobody_knows_comes_in},
            {"two_questions_with_the_same_words_are_two_documents", t_two_questions_with_the_same_words_are_two_documents},
            {"a_design_that_was_written_down_takes_the_agreed_text", t_a_design_that_was_written_down_takes_the_agreed_text},
            {"a_design_that_was_written_down_already_is_set_current", t_a_design_that_was_written_down_already_is_set_current},
            {"a_text_that_was_withdrawn_is_agreed_again_and_holds", t_a_text_that_was_withdrawn_is_agreed_again_and_holds},
            {"a_document_that_is_not_the_paper_is_refused", t_a_document_that_is_not_the_paper_is_refused},
            {"a_text_that_is_not_the_paper_is_refused", t_a_text_that_is_not_the_paper_is_refused},
            {"a_version_is_never_better_than_its_base", t_a_version_is_never_better_than_its_base},
            {"a_text_that_is_there_ends_its_paper", t_a_text_that_is_there_ends_its_paper})
