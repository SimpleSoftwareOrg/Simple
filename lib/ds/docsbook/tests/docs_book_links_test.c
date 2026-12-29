#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { ITEM = 40, SETTLED = 600, TWO = 2, FORTY = 40, LONG_TARGET = 500, ROUNDS = 2000 };

static docs_answer link_folder(uint32_t document, uint8_t made_by, bool wanted, const char *folder) {
    docs_linked event = docsbook_folder(document, made_by, folder);
    event.is_on = wanted ? 1 : 0;
    return docsbook_put(&docs_linked_entry, &event, folder);
}

static uint32_t links_of(uint32_t document) {
    const docs_link *link = docs_book_next_link(docsbook_now(), document, NULL);
    uint32_t count = 0;
    while (link != NULL) {
        count++;
        link = docs_book_next_link(docsbook_now(), document, link);
    }
    return count;
}

static uint32_t agree_design(uint64_t item, uint64_t settled, const char *title, const char *folder) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, item, settled, title);
    uint32_t document = docsbook_now()->counts.all + 1;
    if (docsbook_hand_over(&paper, title) != DOCS_ALLOWED) return 0;
    return link_folder(document, DOCS_MADE_BY_APPROVAL, true, folder) == DOCS_ALLOWED ? document : 0;
}

static docs_answer give_way(uint32_t older, uint32_t newer) {
    docs_state_set event = docsbook_state(older, DOCS_REPLACED, DOCS_BY_PROGRAM);
    event.call = 0;
    event.person = 0;
    event.by_document = newer;
    event.cause = DOCS_CAUSE_NEWER_DESIGN;
    return docsbook_put(&docs_state_set_entry, &event, NULL);
}

static void t_a_line_taken_away_leaves_the_link_of_a_person(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, "lib/till"), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_TEXT, false, "lib/till"), DOCS_NOTHING_NEW);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_TEXT, true, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, links_of(1), 1);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_TEXT, false, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, links_of(1), 1);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, false, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, links_of(1), 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.links, 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.target_bytes, 0);
}

static docs_answer link_item(uint32_t document, docs_item item, uint32_t number) {
    docs_linked event = {.document = document, .target_item = item, .target_number = number, .person = DOCSBOOK_PERSON, .relation = DOCS_ABOUT,
                         .target_kind = DOCS_TARGET_ITEM, .is_on = 1, .made_by = DOCS_MADE_BY_CALL, .author_kind = DOCS_BY_USER};
    return docsbook_put(&docs_linked_entry, &event, NULL);
}

static void t_two_items_with_one_short_number_in_other_keys_are_two(ctest_t *test) {
    docs_item first = {.seq = ITEM, .cluster = 1, .epoch = 1};
    docs_item other = {.seq = ITEM, .cluster = 2, .epoch = 1};
    docs_work left = {.item = first, .number = ITEM};
    docs_work right = {.item = other, .number = ITEM};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, link_item(1, first, ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, link_item(1, other, ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, link_item(1, other, 0), DOCS_NOTHING_NEW);
    CHECK_EQ_U64(test, links_of(1), TWO);
    CHECK(test, !docs_book_same_work(&left, &right));
    right.item.cluster = 1;
    CHECK(test, docs_book_same_work(&left, &right));
}

static void t_a_call_with_the_number_alone_finds_the_work(ctest_t *test) {
    docs_opened opened;
    (void)docsbook_open(0);
    opened = docsbook_opened(DOCS_DESIGN, DOCS_BY_USER, "till");
    opened.item_number = ITEM;
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_close(ITEM + 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, 0);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_slot(docsbook_now(), 1)->leaves_why, DOCS_LEFT_DESIGN);
    CHECK(test, !docs_book_same_work(&(docs_work){0}, &(docs_work){0}));
}

static void t_a_link_to_a_document_needs_the_document(ctest_t *test) {
    docs_linked event = {.document = 1, .target_number = 2, .person = DOCSBOOK_PERSON, .relation = DOCS_FOLLOWS,
                         .target_kind = DOCS_TARGET_DOCUMENT, .is_on = 1, .made_by = DOCS_MADE_BY_CALL, .author_kind = DOCS_BY_USER};
    (void)docsbook_open(0);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, NULL), DOCS_NOT_THERE);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, NULL), DOCS_OTHER_NOT_THERE);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), TWO);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, NULL), DOCS_ALLOWED);
    event.target_version = 1;
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, NULL), DOCS_ALLOWED);
    CHECK_EQ_U64(test, links_of(1), TWO);
}

static void name_target(char target[LONG_TARGET + 1], uint32_t count) {
    memset(target, 'a' + (int)(count % 26), LONG_TARGET);
    for (uint32_t place = 0; place < 4; place++) {
        target[place] = (char)('0' + count % 10);
        count /= 10;
    }
    target[LONG_TARGET] = 0;
}

static void t_the_room_of_a_target_taken_away_is_used_again(ctest_t *test) {
    static char target[LONG_TARGET + 1];
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), 1);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, "lib/stays"), DOCS_ALLOWED);
    for (uint32_t count = 0; count < ROUNDS; count++) {
        const docs_link *link;
        name_target(target, count);
        CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, target), DOCS_ALLOWED);
        link = docs_book_next_link(docsbook_now(), 1, NULL);
        CHECK(test, memcmp(docs_book_target(docsbook_now(), link).text.bytes, target, LONG_TARGET) == 0);
        CHECK(test, docsbook_now()->counts.target_end <= DOCS_BOOK_TARGET_BYTES);
        if (count >= FORTY) name_target(target, count - FORTY);
        if (count >= FORTY) CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, false, target), DOCS_ALLOWED);
    }
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, "lib/stays"), DOCS_NOTHING_NEW);
    CHECK_EQ_U64(test, links_of(1), FORTY + 1);
    CHECK(test, docsbook_now()->counts.links_end <= FORTY + TWO);
}

static void t_pages_that_are_linked_wait_no_more(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_PAGES, ITEM, SETTLED, "p.png");
    docs_linked event = {.document = 1, .person = DOCSBOOK_PERSON, .target_bytes = 5, .relation = DOCS_SHOWS, .target_kind = DOCS_TARGET_PAGES,
                         .is_on = 1, .made_by = DOCS_MADE_BY_APPROVAL, .author_kind = DOCS_BY_USER};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_DESIGN, DOCS_BY_USER, "till"), 1);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_DESIGN), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 1);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting_for_room, 0);
    memcpy(event.target_digest, paper.digest, sizeof event.target_digest);
    event.target_digest[1]++;
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 1);
    event.target_digest[1]--;
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "q.png"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 0);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "r.png"), DOCS_NOTHING_NEW);
}

static void t_pages_wait_on_when_a_link_is_taken_away(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_PAGES, ITEM, SETTLED, "p.png");
    docs_linked event = {.document = 1, .person = DOCSBOOK_PERSON, .target_bytes = 5, .relation = DOCS_SHOWS, .target_kind = DOCS_TARGET_PAGES,
                         .is_on = 1, .made_by = DOCS_MADE_BY_CALL, .author_kind = DOCS_BY_USER};
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_DESIGN, DOCS_BY_USER, "till"), 1);
    memcpy(event.target_digest, paper.digest, sizeof event.target_digest);
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_DESIGN), DOCS_ALLOWED);
    event.is_on = 0;
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, links_of(1), 0);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 1);
    event.is_on = 1;
    event.made_by = DOCS_MADE_BY_APPROVAL;
    CHECK_EQ_I64(test, docsbook_put(&docs_linked_entry, &event, "p.png"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting, 0);
}

static void t_a_design_that_waits_keeps_the_old_one_in_force(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM + 1, SETTLED + TWO, "part");
    (void)docsbook_open(TWO);
    CHECK_EQ_U64(test, agree_design(ITEM, SETTLED, "old", "lib/till"), 1);
    CHECK_EQ_U64(test, agree_design(ITEM + 1, SETTLED + 1, "new", "lib/till"), TWO);
    paper.settled = SETTLED + 1;
    paper.place = 2;
    paper.papers = 2;
    CHECK_EQ_I64(test, docsbook_put(&docs_paper_agreed_entry, &paper, "part"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_wait(DOCS_WAITS_FOR_ROOM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, give_way(1, TWO), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, TWO), DOCS_WAY_ITEM_OPEN);
    CHECK_EQ_I64(test, docsbook_close(ITEM + 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, TWO), DOCS_WAY_DESIGN_WAITS);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), TWO, 1), DOCS_WAY_OLDER);
    CHECK_EQ_I64(test, give_way(1, TWO), DOCS_STATE_FORBIDS);
}

static void t_the_second_design_of_one_approval_saves_the_old_one(ctest_t *test) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, ITEM + 1, SETTLED + 1, "new");
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, agree_design(ITEM, SETTLED, "old", "lib/till"), 1);
    paper.papers = 2;
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "new"), DOCS_ALLOWED);
    paper.place = 2;
    paper.digest[1]++;
    CHECK_EQ_I64(test, docsbook_hand_over(&paper, "part"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, link_folder(2, DOCS_MADE_BY_APPROVAL, true, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_close(ITEM + 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, 2), DOCS_WAY_FREE);
    CHECK_EQ_I64(test, link_folder(3, DOCS_MADE_BY_APPROVAL, true, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, 2), DOCS_WAY_TWO_FILES);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, 3), DOCS_WAY_TWO_FILES);
    CHECK_EQ_I64(test, give_way(1, 2), DOCS_STATE_FORBIDS);
}

static void t_the_design_of_a_part_stands_and_the_list_gives_way(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, agree_design(ITEM, SETTLED, "list", "lib/till"), 1);
    CHECK_EQ_U64(test, agree_design(ITEM + 1, SETTLED + 1, "part", "lib/till/paper"), TWO);
    CHECK_EQ_U64(test, agree_design(ITEM + 2, SETTLED + 2, "list", "lib/till"), 3);
    CHECK_EQ_I64(test, docsbook_close(ITEM + 1), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docsbook_close(ITEM + 2), DOCS_ALLOWED);
    CHECK_EQ_I64(test, give_way(1, TWO), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, TWO), DOCS_WAY_OTHER_FOLDER);
    CHECK_EQ_I64(test, give_way(TWO, 3), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, give_way(1, 3), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_line(docsbook_now(), TWO)->state, DOCS_CURRENT);
}

static void t_a_runbook_does_not_give_way_to_a_design(ctest_t *test) {
    (void)docsbook_open(0);
    CHECK_EQ_U64(test, docsbook_write(DOCS_RUNBOOK, DOCS_BY_USER, "Till"), 1);
    CHECK_EQ_I64(test, docsbook_set(1, DOCS_CURRENT, DOCS_BY_USER), DOCS_ALLOWED);
    CHECK_EQ_I64(test, link_folder(1, DOCS_MADE_BY_CALL, true, "lib/till"), DOCS_ALLOWED);
    CHECK_EQ_U64(test, agree_design(ITEM, SETTLED, "till", "lib/till"), TWO);
    CHECK_EQ_I64(test, docsbook_close(ITEM), DOCS_ALLOWED);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), 1, TWO), DOCS_WAY_NO_DESIGN);
    CHECK_EQ_I64(test, give_way(1, TWO), DOCS_STATE_FORBIDS);
    CHECK_EQ_I64(test, docs_book_gives_way(docsbook_now(), TWO, TWO), DOCS_WAY_NO_DESIGN);
}

static void t_a_chain_is_shown_in_both_directions(ctest_t *test) {
    docs_chain chain;
    (void)docsbook_open(0);
    for (uint32_t document = 1; document <= FORTY; document++) {
        CHECK_EQ_U64(test, docsbook_write(DOCS_PLAN, DOCS_BY_USER, "Plan"), document);
        CHECK_EQ_I64(test, docsbook_set(document, DOCS_CURRENT, DOCS_BY_USER), DOCS_ALLOWED);
        if (document > 1) CHECK_EQ_I64(test, docsbook_replace(document - 1, document, DOCS_BY_USER), DOCS_ALLOWED);
    }
    docs_book_replaced_by(docsbook_now(), FORTY - 3, &chain);
    CHECK_EQ_U64(test, chain.count, 3);
    CHECK_EQ_U64(test, chain.documents[2], FORTY);
    CHECK(test, !chain.more);
    docs_book_replaces(docsbook_now(), 4, &chain);
    CHECK_EQ_U64(test, chain.count, 3);
    CHECK_EQ_U64(test, chain.documents[0], 3);
    CHECK(test, !chain.more);
    docs_book_replaces(docsbook_now(), FORTY, &chain);
    CHECK_EQ_U64(test, chain.count, DOCS_BOOK_CHAIN);
    CHECK(test, chain.more);
    docs_book_replaced_by(docsbook_now(), 1, &chain);
    CHECK_EQ_U64(test, chain.count, DOCS_BOOK_CHAIN);
    CHECK(test, chain.more);
    docs_book_replaces(docsbook_now(), FORTY + 1, &chain);
    CHECK_EQ_U64(test, chain.count, 0);
}

static void t_the_source_of_a_document_that_moved_in_is_kept(ctest_t *test) {
    docs_opened opened;
    const docs_sheet *sheet;
    (void)docsbook_open(0);
    opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    docsbook_digest(opened.source_digest, ITEM);
    opened.source_part = 2;
    opened.source_parts = 3;
    CHECK_EQ_I64(test, docsbook_put(&docs_opened_entry, &opened, "Plan"), DOCS_ALLOWED);
    sheet = docs_book_sheet(docsbook_now(), 1);
    CHECK_EQ_MEM(test, sheet->source_digest, DOCS_DIGEST_BYTES, opened.source_digest, DOCS_DIGEST_BYTES);
    CHECK(test, sheet->source_part == 2 && sheet->source_parts == 3);
}

CTEST_SUITE("docs_book_links",
            {"a_line_taken_away_leaves_the_link_of_a_person", t_a_line_taken_away_leaves_the_link_of_a_person},
            {"two_items_with_one_short_number_in_other_keys_are_two", t_two_items_with_one_short_number_in_other_keys_are_two},
            {"a_call_with_the_number_alone_finds_the_work", t_a_call_with_the_number_alone_finds_the_work},
            {"a_link_to_a_document_needs_the_document", t_a_link_to_a_document_needs_the_document},
            {"the_room_of_a_target_taken_away_is_used_again", t_the_room_of_a_target_taken_away_is_used_again},
            {"pages_that_are_linked_wait_no_more", t_pages_that_are_linked_wait_no_more},
            {"pages_wait_on_when_a_link_is_taken_away", t_pages_wait_on_when_a_link_is_taken_away},
            {"a_design_that_waits_keeps_the_old_one_in_force", t_a_design_that_waits_keeps_the_old_one_in_force},
            {"the_second_design_of_one_approval_saves_the_old_one", t_the_second_design_of_one_approval_saves_the_old_one},
            {"the_design_of_a_part_stands_and_the_list_gives_way", t_the_design_of_a_part_stands_and_the_list_gives_way},
            {"a_runbook_does_not_give_way_to_a_design", t_a_runbook_does_not_give_way_to_a_design},
            {"a_chain_is_shown_in_both_directions", t_a_chain_is_shown_in_both_directions},
            {"the_source_of_a_document_that_moved_in_is_kept", t_the_source_of_a_document_that_moved_in_is_kept})
