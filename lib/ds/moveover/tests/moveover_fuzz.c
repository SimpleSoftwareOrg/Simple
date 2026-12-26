#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/moveover/moveover.h"

enum { RECORD = 3, DRAWN = 512, WEEK = 7, CASES = 20, FACTS = DRAWN + MOVEOVER_PARTS * (WEEK + 1), EIGHT = 8, SIX = 6, NUMBERS = 32 };

static moveover g_book;
static moveover g_before;
static moveover g_again;
static moveover_fact g_facts[FACTS];
static uint32_t g_accepted;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static moveover_fact fact_of(const uint8_t *bytes) {
    static const uint32_t steps[EIGHT] = {0, 1, 1, 1, 1, 1, 2, 2};
    uint32_t kind = bytes[0] % EIGHT;
    moveover_fact fact = {.kind = kind > MOVEOVER_WENT_BACK ? MOVEOVER_DAY : (moveover_kind)kind};
    fact.part = (moveover_part)(bytes[0] / EIGHT % SIX);
    if (fact.part != MOVEOVER_NO_PART && fact.part <= MOVEOVER_CODE) fact.day = g_book.rows[fact.part - 1u].newest_day;
    fact.day += steps[bytes[1] % EIGHT];
    fact.compared = bytes[2] % EIGHT == 0 ? 0 : CASES;
    fact.differed = bytes[2] / EIGHT % 4 == 0 ? 1 : 0;
    fact.explained = bytes[2] / NUMBERS % 2;
    return fact;
}

static uint32_t pens_that_write(moveover_part part) {
    uint32_t pens = 0;
    for (uint32_t number = 0; number <= NUMBERS; number++) {
        if (moveover_may_write(&g_book, part, &(moveover_pen){MOVEOVER_OLD_WAY, number})) pens++;
        if (moveover_may_write(&g_book, part, &(moveover_pen){MOVEOVER_NEW_WAY, number})) pens++;
    }
    return pens;
}

static void check_one_writer(void) {
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_CODE; part++) {
        moveover_pen pen = moveover_writer(&g_book, part);
        require(moveover_may_write(&g_book, part, &pen));
        require(pens_that_write(part) == (pen.number > NUMBERS ? 0u : 1u));
    }
}

static void check_same_writers(void) {
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_CODE; part++) {
        moveover_pen before = moveover_writer(&g_before, part);
        require(moveover_may_write(&g_book, part, &before));
    }
}

static uint32_t largest_number(const moveover *book) {
    uint32_t largest = 0;
    for (uint32_t index = 0; index < MOVEOVER_PARTS; index++) {
        if (book->rows[index].number > largest) largest = book->rows[index].number;
    }
    return largest;
}

static void check_order(void) {
    uint32_t before = largest_number(&g_before);
    uint32_t now = largest_number(&g_book);
    require(now == before || now == before + 1u);
    for (uint32_t index = 1; index < MOVEOVER_PARTS; index++) {
        require(g_book.rows[index].who == MOVEOVER_OLD_WAY || g_book.rows[index - 1u].who == MOVEOVER_NEW_WAY);
    }
}

static void step(const moveover_fact *fact) {
    g_before = g_book;
    if (moveover_apply(&g_book, fact) != MOVEOVER_APPLIED) {
        require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
        return;
    }
    g_facts[g_accepted] = *fact;
    g_accepted++;
    check_order();
    if (fact->kind == MOVEOVER_DAY) {
        check_same_writers();
    } else {
        check_one_writer();
    }
}

static void begin(uint32_t moved) {
    memset(&g_book, 0, sizeof g_book);
    g_accepted = 0;
    check_one_writer();
    for (uint32_t index = 0; index < moved; index++) {
        moveover_fact fact = {.kind = MOVEOVER_DAY, .part = (moveover_part)(index + 1u), .compared = CASES};
        for (fact.day = 1; fact.day <= WEEK; fact.day++) step(&fact);
        step(&(moveover_fact){.kind = MOVEOVER_MOVED, .part = fact.part, .day = WEEK});
    }
    require(g_accepted == moved * (WEEK + 1u));
}

static uint32_t days_after(const moveover_row *row, const moveover_fact *fact) {
    if (fact->compared == 0 || fact->differed > fact->explained) return 0;
    return fact->day - row->newest_day == 1u ? row->quiet_days + 1u : 1u;
}

static void count_again(moveover_row *row, const moveover_fact *fact) {
    row->quiet_days = days_after(row, fact);
    row->newest_day = fact->day;
    row->compared += fact->compared;
}

static void change_again(moveover_row *row, moveover_kind kind, uint32_t change) {
    if (kind == MOVEOVER_MOVED || row->who == MOVEOVER_NEW_WAY) row->number = change;
    row->who = kind == MOVEOVER_MOVED ? MOVEOVER_NEW_WAY : MOVEOVER_OLD_WAY;
    if (kind == MOVEOVER_WENT_BACK) row->quiet_days = 0;
}

static moveover_row second(moveover_part part) {
    moveover_row row = {0};
    uint32_t change = 0;
    for (uint32_t index = 0; index < g_accepted; index++) {
        const moveover_fact *fact = &g_facts[index];
        bool behind = fact->kind == MOVEOVER_WENT_BACK && fact->part < part;
        if (fact->kind != MOVEOVER_DAY) change++;
        if (fact->part != part && !behind) continue;
        if (fact->kind == MOVEOVER_DAY) {
            count_again(&row, fact);
        } else {
            change_again(&row, fact->kind, change);
        }
    }
    return row;
}

static void check_end(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(moveover_apply(&g_again, &g_facts[index]) == MOVEOVER_APPLIED);
    require(memcmp(&g_again, &g_book, sizeof g_book) == 0);
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_CODE; part++) {
        moveover_row row = second(part);
        require(memcmp(&row, &g_book.rows[part - 1u], sizeof row) == 0);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t drawn = size == 0 ? 0 : (size - 1u) / RECORD;
    begin(size == 0 ? 0 : data[0] % (MOVEOVER_PARTS + 1u));
    for (size_t index = 0; index < drawn && index < DRAWN; index++) {
        moveover_fact fact = fact_of(&data[1u + index * RECORD]);
        step(&fact);
    }
    check_end();
    return 0;
}
