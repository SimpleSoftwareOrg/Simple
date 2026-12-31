#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/press/clubd_press_desk.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

enum { EXCHANGE_ANSWER_BYTES = 4096, EXCHANGE_TICKET = 700100 };

static char exchange_answer[EXCHANGE_ANSWER_BYTES];

static bool exchange_under_way(void) {
    return clubd_press_desk_under_way(clubd_blocks_page.presses.context);
}

static bool exchange_tap(void) {
    return page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash) &&
           page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01") == 200 && page_ask_read_number(page_ask_number);
}

static bool exchange_yes(pageserve_press *press) {
    *press = (pageserve_press){.handle = {.ticket = EXCHANGE_TICKET, .person = 1, .place = 0},
                               .starts = 1, .person = {.number = 1, .standing = PAGESERVE_KNOWN}, .form = PRESSBODY_YES};
    return posting_fields_parse_hex(core_str_from_cstr(page_ask_number), press->number, sizeof press->number) && clubd_press_begin(NULL, press);
}

static pageserve_step exchange_step(const pageserve_press *press) {
    core_buf_t text;
    pageserve_press_answer answer = {.text = &text};
    return core_buf_init(&text, exchange_answer, sizeof exchange_answer) ? clubd_press_step(NULL, &press->handle, &answer) : PAGESERVE_FAILED;
}

static void t_a_lost_question_is_said_and_can_be_asked_again(ctest_t *test) {
    CHECK(test, page_ask_start(page_ask_on_lines) && exchange_tap());
    CHECK(test, !exchange_under_way());
    CHECK(test, keys_kit_restart());
    page_ask_install_ports();
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, exchange_tap());
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

static void t_a_press_is_under_way_until_its_answer_is_taken(ctest_t *test) {
    pageserve_press press;
    CHECK(test, page_ask_start(page_ask_on_lines) && exchange_tap());
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK(test, exchange_yes(&press));
    CHECK(test, exchange_under_way());
    CHECK_EQ_I64(test, exchange_step(&press), PAGESERVE_WAITS);
    CHECK(test, page_kit_wait());
    CHECK(test, exchange_under_way());
    CHECK_EQ_I64(test, exchange_step(&press), PAGESERVE_DONE);
    CHECK(test, !exchange_under_way());
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ANSWERED), 1);
}

static void t_a_press_answered_by_the_page_server_is_no_longer_under_way(ctest_t *test) {
    CHECK(test, page_ask_start(page_ask_on_lines) && exchange_tap());
    CHECK(test, !exchange_under_way());
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK(test, !exchange_under_way());
}

static void t_a_press_whose_person_left_is_under_way_until_it_ends(ctest_t *test) {
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, !exchange_under_way());
    CHECK(test, page_ask_hold_person_press(1));
    CHECK(test, exchange_under_way());
    CHECK(test, page_kit_wait());
    CHECK(test, !exchange_under_way());
}

CTEST_SUITE("clubd_page_press_exchange", {"a_lost_question_is_said_and_can_be_asked_again", t_a_lost_question_is_said_and_can_be_asked_again},
            {"a_press_is_under_way_until_its_answer_is_taken", t_a_press_is_under_way_until_its_answer_is_taken},
            {"a_press_answered_by_the_page_server_is_no_longer_under_way", t_a_press_answered_by_the_page_server_is_no_longer_under_way},
            {"a_press_whose_person_left_is_under_way_until_it_ends", t_a_press_whose_person_left_is_under_way_until_it_ends})
