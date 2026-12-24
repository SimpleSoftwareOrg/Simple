#include <string.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "ctest/ctest.h"

static desk_pages_plan pages_loaded;
static desk_pages pages_whole;
static pageread_question pages_question;

static void t_the_question_names_the_screen(ctest_t *test) {
    static const char tail[] = "form.test.example/homeSigned in as test_club\0\5Title\23player.test.example";
    pageread_wanted wanted;
    CHECK(test, desk_pages_look(&pages_loaded));
    work_page_asked asked = desk_pages_question(&pages_loaded, 0u, 0u);
    CHECK(test, desk_pages_compose(&pages_loaded, &asked, &pages_question));
    memcpy(&wanted, pages_question.bytes, sizeof wanted);
    CHECK_EQ_U64(test, wanted.request_num, 41u);
    CHECK_EQ_U64(test, wanted.kind, PAGEREAD_KIND_SCREEN);
    CHECK_EQ_U64(test, wanted.mark_role, PAGETREE_ROLE_TEXT);
    CHECK_EQ_MEM(test, pages_question.bytes + PAGEREAD_WANTED_BYTES, pages_question.len - PAGEREAD_WANTED_BYTES, tail, sizeof tail - 1u);
}

static void t_a_long_screen_goes_in_parts(ctest_t *test) {
    pageread_wanted wanted;
    CHECK(test, desk_pages_look(&pages_loaded));
    work_page_asked asked = desk_pages_question(&pages_loaded, 1u, 1u);
    CHECK(test, desk_pages_compose(&pages_loaded, &asked, &pages_question));
    memcpy(&wanted, pages_question.bytes, sizeof wanted);
    CHECK_EQ_U64(test, wanted.items_len, 2u + 5u);
    asked.part = 2u;
    CHECK(test, !desk_pages_compose(&pages_loaded, &asked, &pages_question));
    asked = desk_pages_question(&pages_loaded, 2u, 0u);
    CHECK(test, !desk_pages_compose(&pages_loaded, &asked, &pages_question));
}

static void t_another_plan_asks_nothing(ctest_t *test) {
    CHECK(test, desk_pages_look(&pages_loaded));
    work_page_asked asked = desk_pages_question(&pages_loaded, 0u, 0u);
    asked.site_hash[31] ^= 1u;
    CHECK(test, !desk_pages_compose(&pages_loaded, &asked, &pages_question));
    asked = desk_pages_question(&pages_loaded, 0u, 0u);
    asked.plan_hash[0] ^= 1u;
    CHECK(test, !desk_pages_compose(&pages_loaded, &asked, &pages_question));
    asked = desk_pages_question(&pages_loaded, 0u, 0u);
    pages_loaded.ready = false;
    CHECK(test, !desk_pages_compose(&pages_loaded, &asked, &pages_question));
}

static void t_an_event_becomes_a_question_or_only_its_number(ctest_t *test) {
    CHECK(test, desk_pages_look(&pages_whole.loaded));
    work_page_asked asked = desk_pages_question(&pages_whole.loaded, 0u, 0u);
    unsigned char bytes[sizeof asked];
    evhost_delivery event = {.head = {.kind = WORK_PAGE_ASKED, .len = sizeof asked}, .payload = bytes};
    memcpy(bytes, &asked, sizeof asked);
    desk_pages_fill(&pages_whole, &event, &pages_question);
    CHECK(test, pages_question.len > PAGEREAD_WANTED_BYTES);
    CHECK_EQ_MEM(test, pages_question.bytes, sizeof asked.request_num, &asked.request_num, sizeof asked.request_num);
    asked.plan_hash[0] ^= 1u;
    memcpy(bytes, &asked, sizeof asked);
    desk_pages_fill(&pages_whole, &event, &pages_question);
    CHECK_EQ_U64(test, pages_question.len, sizeof asked.request_num);
    event.head.len = sizeof asked - 1u;
    desk_pages_fill(&pages_whole, &event, &pages_question);
    CHECK_EQ_U64(test, pages_question.len, sizeof asked.request_num);
}

CTEST_SUITE("desk_pages_ask",
            {"the_question_names_the_screen", t_the_question_names_the_screen},
            {"a_long_screen_goes_in_parts", t_a_long_screen_goes_in_parts},
            {"another_plan_asks_nothing", t_another_plan_asks_nothing},
            {"an_event_becomes_a_question_or_only_its_number", t_an_event_becomes_a_question_or_only_its_number})
