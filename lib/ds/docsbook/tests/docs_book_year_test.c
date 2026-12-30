#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum {
    DAYS = 365,
    DESIGNS = 300,
    ANSWERS = 50,
    WITH_A_FOLDER = 30,
    FOLDERS = 600,
    ALMOST_FULL = 90,
    HOLDS_AT_MOST = 3350,
    DAY_THE_LIST_IS_ALMOST_FULL = 337
};

typedef struct docs_year {
    uint32_t wrong;
    uint32_t most;
    uint32_t early;
    uint32_t almost_full;
    uint32_t in_folder[FOLDERS];
} docs_year;

static docs_year year;

static void expect(bool holds) {
    if (!holds) year.wrong++;
}

static uint64_t item_of(uint32_t day, uint32_t count) {
    return 1 + (uint64_t)day * DESIGNS + count;
}

static void agree_design(uint32_t day, uint32_t count) {
    uint64_t item = item_of(day, count);
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DESIGN, item, 1000000 + item, "till");
    expect(docsbook_hand_over(&paper, "till") == DOCS_ALLOWED);
}

static void name_folder(uint32_t document, uint32_t folder) {
    char text[] = "lib/000";
    docs_linked link;
    text[4] = (char)('0' + folder / 100);
    text[5] = (char)('0' + folder / 10 % 10);
    text[6] = (char)('0' + folder % 10);
    link = docsbook_folder(document, DOCS_MADE_BY_APPROVAL, text);
    expect(docsbook_put(&docs_linked_entry, &link, text) == DOCS_ALLOWED);
}

static void work_through(uint32_t day) {
    for (uint32_t count = 0; count < DESIGNS; count++) {
        agree_design(day, count);
        if (count < WITH_A_FOLDER) name_folder(docsbook_now()->counts.all, (day * WITH_A_FOLDER + count) % FOLDERS);
    }
    for (uint32_t count = 0; count < ANSWERS; count++) {
        uint64_t settled = 500000000 + (uint64_t)day * 2 * ANSWERS + 2 * (uint64_t)count;
        docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DECISION, 0, settled, "Mails");
        expect(docsbook_hand_over(&paper, "Mails") == DOCS_ALLOWED);
    }
}

static void give_way(uint32_t older, uint32_t newer) {
    docs_state_set event = docsbook_state(older, DOCS_REPLACED, DOCS_BY_PROGRAM);
    event.call = 0;
    event.person = 0;
    event.by_document = newer;
    event.cause = DOCS_CAUSE_NEWER_DESIGN;
    expect(docsbook_put(&docs_state_set_entry, &event, NULL) == DOCS_ALLOWED);
}

static void close_what_was_agreed(uint32_t day) {
    for (uint32_t count = 0; count < DESIGNS; count++) {
        uint32_t newer = 1 + day * (DESIGNS + ANSWERS) + count;
        uint32_t *held = &year.in_folder[(day * WITH_A_FOLDER + count) % FOLDERS];
        expect(docsbook_close(item_of(day, count)) == DOCS_ALLOWED);
        if (count >= WITH_A_FOLDER) continue;
        if (*held != 0) give_way(*held, newer);
        *held = newer;
    }
}

static void let_leave(uint32_t day) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + day)};
    while (docs_book_leaver(docsbook_now(), &leavers)) {
        year.early += leavers.next.early;
        expect(docsbook_put(&docs_left_entry, &leavers.next, NULL) == DOCS_ALLOWED);
        leavers.named = 0;
    }
}

static void look(uint32_t day) {
    uint32_t table;
    uint32_t fill = docs_book_fill(docsbook_now(), &table);
    uint32_t documents = docsbook_now()->counts.documents;
    if (documents > year.most) year.most = documents;
    if (fill >= ALMOST_FULL && year.almost_full == 0) year.almost_full = table == DOCS_TABLE_ALL ? day : 1;
}

static void t_a_year_at_350_a_day_never_fills_the_book(ctest_t *test) {
    year = (docs_year){0};
    (void)docsbook_open(0);
    for (uint32_t day = 0; day < DAYS; day++) {
        docsbook_day(DOCSBOOK_FIRST_DAY + day);
        let_leave(day);
        if (day > 0) close_what_was_agreed(day - 1);
        work_through(day);
        look(day);
    }
    CHECK_EQ_U64(test, year.wrong, 0);
    CHECK_EQ_U64(test, year.early, 0);
    CHECK_EQ_U64(test, year.most, HOLDS_AT_MOST);
    CHECK_EQ_U64(test, year.almost_full, DAY_THE_LIST_IS_ALMOST_FULL);
    CHECK_EQ_U64(test, docsbook_now()->counts.all, DAYS * (DESIGNS + ANSWERS));
    CHECK_EQ_U64(test, docsbook_now()->counts.waiting + docsbook_now()->counts.waiting_in_the_log, 0);
}

CTEST_SUITE("docs_book_year", {"a_year_at_350_a_day_never_fills_the_book", t_a_year_at_350_a_day_never_fills_the_book})
