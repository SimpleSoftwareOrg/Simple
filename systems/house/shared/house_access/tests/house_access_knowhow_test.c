#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static const house_article_facts staff_article = {.access = 1};
static const house_article_facts owners_article = {.access = 2};
static const uint8_t article_reads[] = {3, 4, 5};
static const uint8_t article_writes[] = {7, 8, 9, 10, 11, 12, 13};

static void t_owner_may_do_every_knowhow_action(ctest_t *test) {
    house_caller owner = house_bench_owner();
    for (uint8_t action = 1; action <= 13; action++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, action, &staff_article), 1, 1));
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, action, &owners_article), 1, 1));
    }
}

static void t_staff_read_staff_articles(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    for (size_t index = 0; index < sizeof article_reads; index++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_reads[index], &staff_article), 1, 1));
    }
}

static void t_staff_may_not_write_staff_articles(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    staff.door = true;
    for (size_t index = 0; index < sizeof article_writes; index++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_writes[index], &staff_article), 2, 2));
    }
}

static void t_owners_articles_are_not_found_for_staff(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    for (size_t index = 0; index < sizeof article_reads; index++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_reads[index], &owners_article), 3, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_reads[index], NULL), 3, 3));
    }
    for (size_t index = 0; index < sizeof article_writes; index++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_writes[index], &owners_article), 3, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, article_writes[index], NULL), 3, 3));
    }
}

static void t_staff_list_and_search(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 1, NULL), 1, 1));
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 2, NULL), 1, 1));
}

static void t_staff_create_staff_articles_only(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 1, 1));
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &owners_article), 2, 2));
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, NULL), 2, 2));
    staff.door = true;
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 1, 1));
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &owners_article), 2, 2));
}

static void t_outsiders_may_not_create(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    staff.active = false;
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 2, 2));
    staff = house_bench_staff(9);
    staff.role = 0;
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 2, 2));
    staff = house_bench_staff(9);
    staff.caller_class = 2;
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 2, 2));
    staff = house_bench_staff(0);
    CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &staff_article), 2, 2));
    CHECK(test, house_bench_is(house_bench_knowhow(NULL, 6, &staff_article), 2, 2));
}

static void t_missing_article_is_not_found_for_owners(ctest_t *test) {
    house_caller owner = house_bench_owner();
    for (uint8_t action = 3; action <= 13; action++) {
        if (action == 6) continue;
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, action, NULL), 3, 3));
    }
    CHECK(test, house_bench_is(house_bench_knowhow(&owner, 6, NULL), 1, 1));
}

static void t_unknown_article_access_is_refused(ctest_t *test) {
    static const uint8_t accesses[] = {0, 3, 255};
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    for (size_t index = 0; index < sizeof accesses; index++) {
        house_article_facts article = {.access = accesses[index]};
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, 3, &article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, 7, &article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, 3, &article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, 6, &article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&staff, 6, &article), 2, 2));
    }
}

static void t_unknown_knowhow_actions_are_refused(ctest_t *test) {
    static const uint8_t unknown[] = {0, 14, 15, 255};
    house_caller owner = house_bench_owner();
    for (size_t index = 0; index < sizeof unknown; index++) {
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, unknown[index], &staff_article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(&owner, unknown[index], NULL), 2, 2));
    }
}

CTEST_SUITE("house_access_knowhow",
            {"owner_may_do_every_knowhow_action", t_owner_may_do_every_knowhow_action},
            {"staff_read_staff_articles", t_staff_read_staff_articles},
            {"staff_may_not_write_staff_articles", t_staff_may_not_write_staff_articles},
            {"owners_articles_are_not_found_for_staff", t_owners_articles_are_not_found_for_staff},
            {"staff_list_and_search", t_staff_list_and_search},
            {"staff_create_staff_articles_only", t_staff_create_staff_articles_only},
            {"outsiders_may_not_create", t_outsiders_may_not_create},
            {"missing_article_is_not_found_for_owners", t_missing_article_is_not_found_for_owners},
            {"unknown_article_access_is_refused", t_unknown_article_access_is_refused},
            {"unknown_knowhow_actions_are_refused", t_unknown_knowhow_actions_are_refused})
