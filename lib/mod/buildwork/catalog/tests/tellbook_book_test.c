#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/tellbook_book.h"

static void t_an_empty_book_says_so(ctest_t *test) {
    CHECK(test, !tellbook_book_filled());
}

CTEST_SUITE("tellbook_book", {"an_empty_book_says_so", t_an_empty_book_says_so})
