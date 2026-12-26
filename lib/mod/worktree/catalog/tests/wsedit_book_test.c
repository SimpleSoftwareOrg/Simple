#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/wsedit_book.h"

static void t_the_book_brings_the_events_it_will_hold(ctest_t *test) {
    CHECK_EQ_STR(test, worktree_library.name, "worktree");
}

CTEST_SUITE("wsedit_book", {"the_book_brings_the_events_it_will_hold", t_the_book_brings_the_events_it_will_hold})
