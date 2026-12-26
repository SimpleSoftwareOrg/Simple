#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { STOP_ROWS = 16, STEP = 101 };

typedef struct stop_store {
    itembook_state state;
    itembook_row rows[STOP_ROWS];
} stop_store;

typedef itembook_rc (*fact_fn)(const itembook *book);

static stop_store g_first;
static stop_store g_second;
static stop_store g_whole;
static itembook g_book_first = {.state = &g_first.state, .rows = g_first.rows, .capacity = STOP_ROWS};
static itembook g_book_second = {.state = &g_second.state, .rows = g_second.rows, .capacity = STOP_ROWS};
static itembook g_book_whole = {.state = &g_whole.state, .rows = g_whole.rows, .capacity = STOP_ROWS};

static itembook_rc open_goal(const itembook *book, uint64_t seq, uint64_t parks) {
    itembook_item item = itembook_kit_item(seq, 0);
    itembook_key parked = {.seq = parks};
    item.kind = ITEMBOOK_GOAL;
    return itembook_goal_opened(book, &item, &parked).rc;
}

static itembook_rc end_step(const itembook *book, uint64_t step, uint64_t tokens, itembook_costs costs) {
    itembook_end fact = {.item = {.seq = 6}, .step = {.seq = step}, .tokens = tokens, .money = UINT64_MAX, .seconds = 5, .costs = costs};
    return itembook_step_ended(book, &fact);
}

static itembook_rc start_step(const itembook *book, uint64_t step) {
    return itembook_step_started(book, &(itembook_begin){.item = {.seq = 6}, .step = {.seq = step}});
}

static itembook_rc fact_goal_1(const itembook *book) { return open_goal(book, 1, 0); }
static itembook_rc fact_goal_2(const itembook *book) { return open_goal(book, 2, 0); }
static itembook_rc fact_goal_3(const itembook *book) { return open_goal(book, 3, 0); }
static itembook_rc fact_goal_4(const itembook *book) { return open_goal(book, 4, 0); }
static itembook_rc fact_goal_5(const itembook *book) { return open_goal(book, 5, 2); }
static itembook_rc fact_part_6(const itembook *book) {
    itembook_item item = itembook_kit_item(6, 5);
    return itembook_opened(book, &item).rc;
}
static itembook_rc fact_limit(const itembook *book) {
    itembook_limit fact = {.item = {.seq = 6}, .tokens = 1000, .money = UINT64_MAX, .minutes = 10};
    return itembook_limited(book, &fact);
}
static itembook_rc fact_start_1(const itembook *book) { return start_step(book, STEP); }
static itembook_rc fact_start_2(const itembook *book) { return start_step(book, STEP + 1); }
static itembook_rc fact_end_1(const itembook *book) { return end_step(book, STEP, 10, ITEMBOOK_COSTS_NO_TRY); }
static itembook_rc fact_end_2(const itembook *book) { return end_step(book, STEP + 1, 20, ITEMBOOK_FAULT_OF_THE_WORK); }
static itembook_rc fact_start_3(const itembook *book) { return start_step(book, STEP + 2); }
static itembook_rc fact_end_3(const itembook *book) { return end_step(book, STEP + 2, 0, ITEMBOOK_FAULT_OF_THE_WORK); }
static itembook_rc fact_start_4(const itembook *book) { return start_step(book, STEP + 3); }
static itembook_rc fact_end_4(const itembook *book) { return end_step(book, STEP + 3, 0, ITEMBOOK_FAULT_OF_THE_WORK); }
static itembook_rc fact_go_on(const itembook *book) {
    itembook_key key = {.seq = 6};
    return itembook_goes_on(book, &key);
}
static itembook_rc fact_park(const itembook *book) {
    itembook_key key = {.seq = 3};
    return itembook_goal_parked(book, &key);
}
static itembook_rc fact_resume(const itembook *book) {
    itembook_key key = {.seq = 3};
    itembook_key parked = {0};
    return itembook_goal_resumed(book, &key, &parked);
}
static itembook_rc fact_start_5(const itembook *book) { return start_step(book, STEP + 4); }
static itembook_rc fact_close(const itembook *book) {
    return itembook_closed(book, &(itembook_close){.item = {.seq = 6}, .time_ms = KIT_TIME, .how = ITEMBOOK_DONE});
}

static const fact_fn g_facts[] = {
    fact_goal_1, fact_goal_2, fact_goal_3, fact_goal_4, fact_goal_5, fact_part_6, fact_limit, fact_start_1,
    fact_start_2, fact_end_1, fact_end_2, fact_start_3, fact_end_3, fact_start_4, fact_end_4, fact_go_on,
    fact_park, fact_resume, fact_start_5, fact_close,
};

enum { FACT_COUNT = sizeof g_facts / sizeof g_facts[0] };

static void fold_range(ctest_t *test, const itembook *book, uint32_t from, uint32_t end) {
    for (uint32_t index = from; index < end; index++) CHECK_EQ_U64(test, g_facts[index](book), ITEMBOOK_APPLIED);
}

static void t_the_same_facts_give_the_same_bytes_with_a_stop_at_every_fact(ctest_t *test) {
    memset(&g_whole, 0, sizeof g_whole);
    fold_range(test, &g_book_whole, 0, FACT_COUNT);
    for (uint32_t stop = 0; stop <= FACT_COUNT; stop++) {
        memset(&g_first, 0, sizeof g_first);
        fold_range(test, &g_book_first, 0, stop);
        memcpy(&g_second, &g_first, sizeof g_second);
        memset(&g_first, 255, sizeof g_first);
        fold_range(test, &g_book_second, stop, FACT_COUNT);
        CHECK_EQ_MEM(test, &g_second, sizeof g_second, &g_whole, sizeof g_whole);
    }
}

CTEST_SUITE("itembook_stop",
            {"the_same_facts_give_the_same_bytes_with_a_stop_at_every_fact",
             t_the_same_facts_give_the_same_bytes_with_a_stop_at_every_fact})

