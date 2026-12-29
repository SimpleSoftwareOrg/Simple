#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static const char MARK[] = "/look?mark";
static uint64_t mark_now;

static uint64_t mark_of(void *context) {
    return context == NULL ? 0 : mark_now;
}

static bool mark_start(void) {
    if (!pageserve_kit_start()) return false;
    pageserve_kit_driver.config.asks.mark = mark_of;
    mark_now = 41;
    return true;
}

static pageserve_kit_client *mark_asked(const char *person) {
    pageserve_kit_ask ask = pageserve_kit_get(MARK);
    if (person != NULL) ask.token = pageserve_kit_token(person);
    pageserve_kit_client *client = pageserve_kit_send(&ask);
    pageserve_kit_turns(2);
    return client;
}

static void t_the_mark_is_a_number_and_no_look(ctest_t *test) {
    CHECK(test, mark_start());
    pageserve_kit_client *client = mark_asked(NULL);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, "{\"mark\":41}") && pageserve_kit_says(client, "\r\nCache-Control: no-store\r\n"));
    mark_now = UINT64_MAX;
    CHECK(test, pageserve_kit_body_is(mark_asked(NULL), "{\"mark\":18446744073709551615}"));
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void t_a_page_without_a_mark_knows_no_such_address(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_target(MARK), 400);
    CHECK(test, mark_start());
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?mark=1"), 400);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?marks"), 400);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void t_only_a_person_the_house_knows_is_told(ctest_t *test) {
    CHECK(test, mark_start());
    pageserve_kit_asked.person.standing = PAGESERVE_NOBODY;
    pageserve_kit_client *client = mark_asked(NULL);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 403);
    CHECK(test, pageserve_kit_body_is(client, "{}"));
}

static void t_sixty_a_minute_and_the_looks_stay_free(ctest_t *test) {
    uint32_t told = 0;
    CHECK(test, mark_start());
    while (told < 100 && pageserve_kit_told_target(MARK) == 200) told++;
    CHECK_EQ_U64(test, told, PAGESERVE_RECEIPTS);
    CHECK_EQ_U64(test, pageserve_kit_told_target(MARK), 429);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    pageserve_kit_wait(60000);
    CHECK_EQ_U64(test, pageserve_kit_told_target(MARK), 200);
}

CTEST_SUITE("pageserve_mark", {"the_mark_is_a_number_and_no_look", t_the_mark_is_a_number_and_no_look},
            {"a_page_without_a_mark_knows_no_such_address", t_a_page_without_a_mark_knows_no_such_address},
            {"only_a_person_the_house_knows_is_told", t_only_a_person_the_house_knows_is_told},
            {"sixty_a_minute_and_the_looks_stay_free", t_sixty_a_minute_and_the_looks_stay_free})
