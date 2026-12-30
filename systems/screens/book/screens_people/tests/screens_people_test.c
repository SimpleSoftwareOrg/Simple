#include <string.h>

#include "ctest/ctest.h"
#include "systems/screens/book/screens_people/tests/screens_people_bench.h"

static const char *const owner_emails[] = {"Owner@Example.com", "boss@example.com"};

static void t_an_owner_is_who_has_a_listed_email(ctest_t *test) {
    CHECK(test, screens_people_bench_open());
    CHECK_EQ_I64(test, screens_people_bench_added(3, "Ana Example", "owner@example.com"), EVTEST_OK);
    CHECK(test, !screens_people_bench_owner(3));
    CHECK_EQ_I64(test, screens_people_bench_owners(2, owner_emails), EVTEST_OK);
    CHECK(test, screens_people_bench_owner(3));
    CHECK(test, !screens_people_bench_owner(0));
    CHECK(test, !screens_people_bench_owner(4));
    CHECK(test, !screens_people_bench_owner(129));
    CHECK(test, !screens_people_owns(NULL, 3));
}

static void t_a_new_email_or_a_removal_takes_the_right_away(ctest_t *test) {
    CHECK(test, screens_people_bench_open());
    CHECK_EQ_I64(test, screens_people_bench_owners(1, owner_emails), EVTEST_OK);
    CHECK_EQ_I64(test, screens_people_bench_added(5, "Bo Example", "OWNER@example.COM"), EVTEST_OK);
    CHECK(test, screens_people_bench_owner(5));
    CHECK_EQ_I64(test, screens_people_bench_email(5, "bo@example.com"), EVTEST_OK);
    CHECK(test, !screens_people_bench_owner(5));
    CHECK_EQ_I64(test, screens_people_bench_email(5, "owner@example.com"), EVTEST_OK);
    CHECK(test, screens_people_bench_owner(5));
    CHECK_EQ_I64(test, screens_people_bench_removed(5), EVTEST_OK);
    CHECK(test, !screens_people_bench_owner(5));
}

static void t_an_older_fact_that_comes_later_gives_no_right_back(ctest_t *test) {
    CHECK(test, screens_people_bench_open());
    CHECK_EQ_I64(test, screens_people_bench_owners(1, owner_emails), EVTEST_OK);
    screens_people_bench_source(20);
    CHECK_EQ_I64(test, screens_people_bench_removed(4), EVTEST_OK);
    screens_people_bench_source(10);
    CHECK_EQ_I64(test, screens_people_bench_added(4, "Gone Example", "owner@example.com"), EVTEST_OK);
    CHECK(test, !screens_people_bench_owner(4));
    CHECK_EQ_U64(test, screens_people_bench_book()->unapplied, 0);
}

static void t_the_newest_name_stands(ctest_t *test) {
    CHECK(test, screens_people_bench_open());
    CHECK_EQ_I64(test, screens_people_bench_added(4, "Di Example", "di@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, screens_people_bench_named(4, "Di Other"), EVTEST_OK);
    CHECK(test, core_str_eq(screens_people_name(screens_people_bench_book(), 4), core_str_from_cstr("Di Other")));
    CHECK_EQ_U64(test, screens_people_name(screens_people_bench_book(), 9).len, 0);
}

CTEST_SUITE("screens_people",
            {"an_owner_is_who_has_a_listed_email", t_an_owner_is_who_has_a_listed_email},
            {"a_new_email_or_a_removal_takes_the_right_away", t_a_new_email_or_a_removal_takes_the_right_away},
            {"an_older_fact_that_comes_later_gives_no_right_back", t_an_older_fact_that_comes_later_gives_no_right_back},
            {"the_newest_name_stands", t_the_newest_name_stands})
