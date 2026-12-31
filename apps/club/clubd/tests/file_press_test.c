#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/tests/form_kit.h"
#include "apps/club/clubd/tests/keys_kit.h"
#include "ctest/ctest.h"

enum { PRESS_PERSON = 2, PRESS_TICKET = 700200, PRESS_THING_BYTES = 24, PRESS_ANSWER_BYTES = 4096 };

static const char CREATED[] = "Created article ";
static rootapp application;
static char thing[PRESS_THING_BYTES];
static char answer_text[PRESS_ANSWER_BYTES];

static bool article_named(void) {
    const char *said = strstr(keys_kit_reply, CREATED);
    size_t digits = said == NULL ? 0 : strspn(said + strlen(CREATED), "0123456789");
    if (digits == 0 || digits >= sizeof thing) return false;
    memcpy(thing, said + strlen(CREATED), digits);
    return true;
}

static bool press_club(void) {
    return page_kit_start_root(&application.config, "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n") && page_kit_club() &&
           keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Count the till.\"") && article_named();
}

static pageserve_step press_step(const root_club_page *page, const pageserve_press *press) {
    core_buf_t text;
    pageserve_press_answer answer = {.text = &text};
    memset(answer_text, 0, sizeof answer_text);
    if (!core_buf_init(&text, answer_text, sizeof answer_text)) return PAGESERVE_FAILED;
    return page->presses.ops->step(page->presses.context, &press->handle, &answer);
}

static bool both_say(const root_club_page *first, bool under_way) {
    const root_club_page *blocks = first->switched;
    return first->under_way(first->asks.context) == under_way && blocks->under_way(blocks->asks.context) == under_way;
}

static void t_a_press_holds_the_exchange_from_taken_to_answered(ctest_t *test) {
    const root_club_page *first = NULL;
    const root_club_page *page = NULL;
    CHECK_EQ_STR(test, form_kit_seat(&application, &simple_application), "ready");
    CHECK(test, press_club());
    first = application.config.club_page;
    page = first->switched;
    const pageserve_press press = {.handle = {.ticket = PRESS_TICKET, .person = PRESS_PERSON},
                                   .tap = core_str_from_cstr("knowhow.read"), .thing = core_str_from_cstr(thing), .seen = core_str_from_cstr("1"),
                                   .form = PRESSBODY_TAP, .starts = clubd_kit_sim.starts,
                                   .person = {.number = PRESS_PERSON, .standing = PAGESERVE_KNOWN}, .number = {1}};
    CHECK(test, both_say(first, false));
    CHECK(test, page->presses.ops->begin(page->presses.context, &press));
    CHECK_EQ_I64(test, press_step(page, &press), PAGESERVE_WAITS);
    CHECK_EQ_STR(test, answer_text, "");
    CHECK(test, both_say(first, true));
    CHECK(test, page_kit_wait() && both_say(first, true));
    CHECK_EQ_I64(test, press_step(page, &press), PAGESERVE_DONE);
    page->presses.ops->drop(page->presses.context, &press.handle);
    CHECK(test, both_say(first, false));
}

CTEST_SUITE("club_file_press", {"a_press_holds_the_exchange_from_taken_to_answered", t_a_press_holds_the_exchange_from_taken_to_answered})
