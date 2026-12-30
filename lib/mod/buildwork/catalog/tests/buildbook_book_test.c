#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildbook_book.h"

static void t_an_empty_book_says_so(ctest_t *test) {
    CHECK(test, !buildbook_book_filled());
}

CTEST_SUITE("buildbook_book", {"an_empty_book_says_so", t_an_empty_book_says_so})
