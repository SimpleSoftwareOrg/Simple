#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/catalog/crew_purse.h"
#include "systems/factory_crew/work/catalog/tests/crew_work_kit.h"

enum { PURSES = 4 };

typedef struct crew_purse_book {
    uint64_t limits[PURSES];
} crew_purse_book;

static void fold_purse_set(void *state, const ev_head *head, const unsigned char *payload) {
    crew_purse_book *book = state;
    crew_purse_set set;
    (void)head;
    memcpy(&set, payload, sizeof set);
    book->limits[set.purse % PURSES] = crew_purse_limit(&set);
}

static uint64_t limit_after(ctest_t *test, crew_purse_book *book, const crew_purse_set *set) {
    const ev_head head = {.len = sizeof *set, .kind = CREW_KIND_PURSE_SET};
    unsigned char payload[sizeof *set];
    memcpy(payload, set, sizeof *set);
    CHECK_EQ_I64(test, crew_work_verdict(&crew_purse_set_entry, payload, sizeof payload), EVCAT_VALID);
    fold_purse_set(book, &head, payload);
    return book->limits[set->purse % PURSES];
}

static void t_a_limit_without_an_act_is_zero(ctest_t *test) {
    crew_purse_book book = {{0}};
    crew_purse_set set = {.purse = 1, .person = 2, .login = 6, .limit = 100, .period = CREW_MONTH, .kind = CREW_PURSE_KEY};
    CHECK_EQ_U64(test, limit_after(test, &book, &set), 0);
    set.act = 9;
    CHECK_EQ_U64(test, limit_after(test, &book, &set), 100);
    set.act = 0;
    CHECK_EQ_U64(test, limit_after(test, &book, &set), 0);
}

CTEST_SUITE("crew_purse", {"a_limit_without_an_act_is_zero", t_a_limit_without_an_act_is_zero})
