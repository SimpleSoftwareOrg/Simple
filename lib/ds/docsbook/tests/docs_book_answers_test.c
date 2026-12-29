#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { ASK = 599, EARLY = 600, LATE = 609, LATEST = 611, ITEM = 40 };

static const docs_line *line_of(uint32_t document) {
    return docs_book_line(docsbook_now(), document);
}

static uint64_t wait_for_room(const docs_paper_agreed *paper) {
    uint64_t agreed = docsbook_put(&docs_paper_agreed_entry, paper, "Mails") == DOCS_ALLOWED ? docsbook_number() : 0;
    return docsbook_wait(DOCS_WAITS_FOR_ROOM) == DOCS_ALLOWED ? agreed : 0;
}

static void open_full_book(ctest_t *test) {
    (void)docsbook_open(1);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
}

static docs_opened opened_for(const docs_paper_agreed *paper, uint64_t agreed) {
    docs_opened event = docsbook_opened(DOCS_DECISION, paper->author_kind, "Mails");
    event.call = 0;
    event.agreed = agreed;
    event.ask = paper->ask;
    event.person = paper->person;
    return event;
}

static docs_answer open_for(const docs_paper_agreed *paper, uint64_t agreed) {
    docs_opened event = opened_for(paper, agreed);
    return docsbook_put(&docs_opened_entry, &event, "Mails");
}

static docs_answer write_for(const docs_paper_agreed *paper, uint64_t agreed, uint32_t document) {
    docs_version_set event = docsbook_version(document, paper->author_kind, paper->settled);
    event.call = 0;
    event.agreed = agreed;
    event.settled = paper->settled;
    event.person = paper->person;
    event.how = paper->how;
    event.origin = paper->origin;
    event.written_us = docsbook_time(DOCSBOOK_FIRST_DAY);
    return docsbook_put(&docs_version_set_entry, &event, NULL);
}

static void t_two_answers_that_wait_come_in_one_after_the_other(ctest_t *test) {
    docs_paper_agreed silence = docsbook_answer(ASK, EARLY, DOCS_HOW_SILENCE, DOCS_BY_PROGRAM);
    docs_paper_agreed owner = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    first = wait_for_room(&silence);
    second = wait_for_room(&owner);
    CHECK(test, first != 0 && second != 0);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_take(first), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
    CHECK_EQ_I64(test, docsbook_take(second), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 3);
    CHECK_EQ_I64(test, docsbook_replace(2, 3, DOCS_BY_OWNER), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 0);
}

static void t_a_user_does_not_open_another_answer_after_an_owner_that_waited(ctest_t *test) {
    docs_paper_agreed owner = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_paper_agreed user = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    first = wait_for_room(&owner);
    second = wait_for_room(&user);
    CHECK(test, first != 0 && second != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_take(first), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(second), DOCS_OWNER_DECIDES);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, 2);
}

static void t_an_answer_that_waited_is_older_than_the_one_that_is_there(ctest_t *test) {
    docs_paper_agreed silence = docsbook_answer(ASK, EARLY, DOCS_HOW_SILENCE, DOCS_BY_PROGRAM);
    docs_paper_agreed user = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    uint64_t waits;
    open_full_book(test);
    waits = wait_for_room(&silence);
    CHECK(test, waits != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_hand_over(&user, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(waits), DOCS_OLDER_PAPER);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, 2);
    docsbook_day(DOCSBOOK_FIRST_DAY + DOCS_BOOK_STAYS_DAYS);
    CHECK_EQ_I64(test, docsbook_leave(2, false), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(waits), DOCS_OLDER_PAPER);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
}

static void t_an_answer_of_an_owner_counts_while_it_waits(ctest_t *test) {
    docs_paper_agreed owner = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_paper_agreed user = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    uint64_t waits;
    open_full_book(test);
    waits = wait_for_room(&owner);
    CHECK(test, waits != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_hand_over(&user, "Mails"), DOCS_OWNER_DECIDES);
    user = docsbook_answer(ASK + 1, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    CHECK_EQ_I64(test, docsbook_hand_over(&user, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(waits), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 3);
}

static void t_a_call_does_not_answer_before_an_owner_who_waits(ctest_t *test) {
    docs_paper_agreed owner = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_opened call;
    open_full_book(test);
    CHECK(test, wait_for_room(&owner) != 0);
    docsbook_now()->limits.documents = 0;
    call = opened_for(&owner, 0);
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &call, "Mails"), DOCS_ALLOWED);
    call.author_kind = DOCS_BY_USER;
    CHECK_EQ_I64(test, docsbook_ask(&docs_opened_entry, &call, "Mails"), DOCS_OWNER_DECIDES);
}

static void t_an_owner_who_answers_later_does_not_stop_the_first_answer(ctest_t *test) {
    docs_paper_agreed user = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_USER);
    docs_paper_agreed owner = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    first = wait_for_room(&user);
    second = wait_for_room(&owner);
    CHECK(test, first != 0 && second != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_take(first), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(second), DOCS_ALLOWED);
    CHECK(test, docs_line_has_mark(line_of(3)) && !docs_line_has_mark(line_of(2)));
}

static void t_a_decision_of_a_piece_of_work_is_another_answer(ctest_t *test) {
    docs_paper_agreed owner = docsbook_paper(DOCS_PAPER_DECISION, ITEM, EARLY, "Mails");
    docs_paper_agreed user = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    uint64_t waits;
    open_full_book(test);
    owner.author_kind = DOCS_BY_OWNER;
    waits = wait_for_room(&owner);
    CHECK(test, waits != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_hand_over(&user, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(waits), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
}

static void t_a_text_that_comes_after_a_newer_answer_is_refused(ctest_t *test) {
    docs_paper_agreed silence = docsbook_answer(ASK, EARLY, DOCS_HOW_SILENCE, DOCS_BY_PROGRAM);
    docs_paper_agreed owner = docsbook_answer(ASK, LATE, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    first = wait_for_room(&silence);
    second = wait_for_room(&owner);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, open_for(&silence, first), DOCS_ALLOWED);
    CHECK_EQ_I64(test, open_for(&owner, second), DOCS_ALLOWED);
    CHECK_EQ_I64(test, write_for(&owner, second, 3), DOCS_ALLOWED);
    CHECK_EQ_I64(test, write_for(&silence, first, 2), DOCS_OLDER_PAPER);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 3);
}

static void t_the_text_of_another_question_is_refused(ctest_t *test) {
    docs_paper_agreed one = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_USER);
    docs_paper_agreed other = docsbook_answer(ASK + 1, LATE, DOCS_HOW_PERSON, DOCS_BY_USER);
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    first = wait_for_room(&one);
    second = wait_for_room(&other);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, open_for(&one, first), DOCS_ALLOWED);
    CHECK_EQ_I64(test, write_for(&other, second, 2), DOCS_FIELDS_CONTRADICT);
    CHECK_EQ_I64(test, write_for(&one, first, 2), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), 2);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK + 1), 0);
}

static void check_two_papers(ctest_t *test, bool in_order) {
    docs_paper_agreed one = docsbook_answer(ASK, EARLY, DOCS_HOW_PERSON, DOCS_BY_USER);
    docs_paper_agreed two;
    uint64_t first;
    uint64_t second;
    open_full_book(test);
    one.papers = 2;
    two = one;
    two.place = 2;
    first = wait_for_room(&one);
    second = wait_for_room(&two);
    CHECK(test, first != 0 && second != 0);
    docsbook_now()->limits.documents = 0;
    CHECK_EQ_I64(test, docsbook_take(in_order ? first : second), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_take(in_order ? second : first), in_order ? DOCS_ALLOWED : DOCS_OLDER_PAPER);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), ASK), in_order ? 3 : 2);
}

static void t_two_papers_of_one_answer_follow_their_place(ctest_t *test) {
    check_two_papers(test, true);
    check_two_papers(test, false);
}

static docs_answer agree_item(uint64_t item, uint64_t settled) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, item, settled, "till");
    return docsbook_put(&docs_paper_agreed_entry, &paper, "till");
}

static docs_answer agree_ask(uint64_t ask, uint64_t settled) {
    docs_paper_agreed paper = docsbook_answer(ask, settled, DOCS_HOW_PERSON, DOCS_BY_USER);
    return docsbook_put(&docs_paper_agreed_entry, &paper, "Mails");
}

static uint32_t agree_many(uint64_t from, uint64_t last) {
    uint32_t wrong = 0;
    for (uint64_t count = from; count <= last; count++) {
        wrong += agree_item(count, EARLY) == DOCS_ALLOWED && agree_ask(count, EARLY) == DOCS_ALLOWED ? 0 : 1;
    }
    return wrong;
}

static void t_a_repeated_hand_over_is_the_newest_one(ctest_t *test) {
    docs_paper_agreed owner = docsbook_answer(1, LATE, DOCS_HOW_PERSON, DOCS_BY_OWNER);
    docs_paper_agreed user = docsbook_answer(1, LATEST, DOCS_HOW_PERSON, DOCS_BY_USER);
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, agree_many(1, DOCS_BOOK_HANDED), 0);
    CHECK_EQ_I64(test, agree_item(1, LATE), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_hand_over(&owner, "Mails"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, agree_many(1 + DOCS_BOOK_HANDED, 2 * DOCS_BOOK_HANDED - 1), 0);
    CHECK_EQ_I64(test, agree_item(1, LATE), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_ask(1, LATE), DOCS_NOTHING_NEW);
    CHECK_EQ_U64(test, docs_book_answer(docsbook_now(), 1), 1);
    CHECK_EQ_I64(test, docsbook_hand_over(&user, "Mails"), DOCS_OWNER_DECIDES);
}

static void t_the_newest_hand_over_counts(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, agree_item(1, EARLY), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(1, EARLY), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(1, LATE), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(1, LATE), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(1, LATE), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_ask(1, LATE), DOCS_NOTHING_NEW);
}

static void t_what_was_handed_over_first_is_forgotten_first(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, agree_many(1, DOCS_BOOK_HANDED), 0);
    CHECK_EQ_I64(test, agree_item(2, LATE), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(2, LATE), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_item(3, EARLY), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_ask(3, EARLY), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_item(2, EARLY), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_ask(2, EARLY), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, agree_item(1, EARLY), DOCS_ALLOWED);
    CHECK_EQ_I64(test, agree_ask(1, EARLY), DOCS_ALLOWED);
}

CTEST_SUITE("docs_book_answers",
            {"two_answers_that_wait_come_in_one_after_the_other", t_two_answers_that_wait_come_in_one_after_the_other},
            {"a_user_does_not_open_another_answer_after_an_owner_that_waited", t_a_user_does_not_open_another_answer_after_an_owner_that_waited},
            {"an_answer_that_waited_is_older_than_the_one_that_is_there", t_an_answer_that_waited_is_older_than_the_one_that_is_there},
            {"an_answer_of_an_owner_counts_while_it_waits", t_an_answer_of_an_owner_counts_while_it_waits},
            {"a_call_does_not_answer_before_an_owner_who_waits", t_a_call_does_not_answer_before_an_owner_who_waits},
            {"an_owner_who_answers_later_does_not_stop_the_first_answer", t_an_owner_who_answers_later_does_not_stop_the_first_answer},
            {"a_decision_of_a_piece_of_work_is_another_answer", t_a_decision_of_a_piece_of_work_is_another_answer},
            {"a_text_that_comes_after_a_newer_answer_is_refused", t_a_text_that_comes_after_a_newer_answer_is_refused},
            {"the_text_of_another_question_is_refused", t_the_text_of_another_question_is_refused},
            {"two_papers_of_one_answer_follow_their_place", t_two_papers_of_one_answer_follow_their_place},
            {"a_repeated_hand_over_is_the_newest_one", t_a_repeated_hand_over_is_the_newest_one},
            {"the_newest_hand_over_counts", t_the_newest_hand_over_counts},
            {"what_was_handed_over_first_is_forgotten_first", t_what_was_handed_over_first_is_forgotten_first})
