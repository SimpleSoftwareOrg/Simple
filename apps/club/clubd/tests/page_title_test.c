#include <string.h>

#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "ctest/ctest.h"
#include "lib/view/words/words.h"

enum { TITLE_FIRST_DAY = 20800, TITLE_DAYS = 800 };

static const char TITLE_PLAIN[] = "Money";

static bool title_is(const char *day_words, size_t capacity, const char *wanted) {
    char place[CLUBD_PAGE_TITLE_BYTES];
    core_buf_t title;
    if (capacity > sizeof place || !core_buf_init(&title, place, capacity)) return false;
    core_str_t said = clubd_page_money_title(core_str_from_cstr(day_words), core_str_from_cstr(TITLE_PLAIN), &title);
    if (!core_str_eq(said, core_str_from_cstr(wanted))) return false;
    return strcmp(wanted, TITLE_PLAIN) != 0 || said.ptr < place || said.ptr >= place + sizeof place;
}

static void t_words_without_a_date_give_the_plain_title(ctest_t *test) {
    CHECK(test, title_is("", CLUBD_PAGE_TITLE_BYTES, TITLE_PLAIN));
    CHECK(test, title_is("Saturday16January", CLUBD_PAGE_TITLE_BYTES, TITLE_PLAIN));
    CHECK(test, title_is("Sa 16 January", CLUBD_PAGE_TITLE_BYTES, TITLE_PLAIN));
}

static void t_the_longest_title_is_whole_and_a_cut_one_is_not_shown(ctest_t *test) {
    CHECK(test, title_is("Wednesday 30 September", CLUBD_PAGE_TITLE_BYTES, "Money, Wed 30 September"));
    CHECK(test, title_is("Wednesday 30 September 2026", CLUBD_PAGE_TITLE_BYTES, "Money, Wed 30 September 2026"));
    CHECK(test, title_is("Wednesday 30 September 2026", sizeof "Money, Wed 30 September", TITLE_PLAIN));
}

static void t_every_day_has_its_whole_title(ctest_t *test) {
    for (int32_t day = TITLE_FIRST_DAY; day < TITLE_FIRST_DAY + TITLE_DAYS; day++) {
        char words[WORDS_LONG_DAY_BYTES];
        char place[CLUBD_PAGE_TITLE_BYTES];
        core_buf_t title;
        size_t length = words_long_day_text(day, words, sizeof words);
        CHECK(test, core_buf_init(&title, place, sizeof place));
        core_str_t said = clubd_page_money_title((core_str_t){words, length}, core_str_from_cstr(TITLE_PLAIN), &title);
        const char *date = memchr(words, ' ', length);
        CHECK(test, date != NULL && said.len == sizeof "Money, Sat" - 1u + (size_t)(words + length - date));
    }
}

CTEST_SUITE("page_title", {"no_date_gives_the_plain_title", t_words_without_a_date_give_the_plain_title},
            {"the_longest_is_whole_a_cut_one_not", t_the_longest_title_is_whole_and_a_cut_one_is_not_shown},
            {"every_day_has_its_whole_title", t_every_day_has_its_whole_title})
