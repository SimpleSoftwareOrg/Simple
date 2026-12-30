#include <string.h>

#include "apps/club/app/club_screens.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { STRIP_PRESS_BYTES = 128 };

static const char strip_shifts[] = "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"says\":\"Your coming nights and times\","
                                   "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"person\",\"with\":{\"page\":\"money\",\"place\":5}},"
                                   "\"blocks\":[{\"block\":\"earlier_nights\"},{\"block\":\"my_shifts\",\"settings\":{\"days\":\"31\"},\"self_titled\":true}]}";
static const char strip_later[] = "{\"name\":\"shifts\",\"title\":\"Later\",\"address\":\"/shifts\",\"need\":[\"basic\"],"
                                  "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"my_shifts\"}]}";

static bool strip_tried(const char *document) {
    return page_screens_try("page", "shifts", document);
}

static void t_the_list_is_worked_out_from_the_two_documents(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/shifts?try=1", "page01", "{\"text\":\"The page is called \\\"Working times\\\", before \\\"My shifts\\\".\"}", "could not be worked out"},
        {"/shifts?try=1", "page01", "\"text\":\"Why: A test\"", "\"text\":\"A test\""},
        {"/shifts?try=1", "page01", "Earlier nights \u00b7 New", "\"_try__here\""},
        {"/shifts?try=1", "page01", "\"label\":\"Working times, changed\"", "\"label\":\"Nights, changed\""},
        {"/shifts?try=1", "page01", "{\"to\":\"/shifts?try=1.before\",\"turn\":true}", "\"to\":\"/shifts?try=1.before\"}"},
    };
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, strip_tried(strip_shifts) ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_before_is_what_stands_in_the_page_and_in_the_menu(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/shifts?try=1.before", "page01", "Trying: you see what everybody has now", "\"label\":\"Working times\""},
        {"/shifts?try=1.before", "page01", "\"label\":\"My shifts\"", ", changed\""},
        {"/shifts?try=1.before", "page01", "\"title\":\"My shifts\"", "### Earlier nights"},
        {"/shifts?try=1.before", "page01", "\"name\":\"screens.keep\"", "\u00b7 New"},
        {"/nights?try=1.before", "page01", "\"label\":\"My shifts\"", "\"label\":\"Working times\""},
        {"/nights?try=1.before", "page01", "\"to\":\"/shifts?try=1.before\"}", "\"to\":\"/shifts?try=1\"}"},
        {"/nights?try=1.before", "page01", "{\"to\":\"/nights?try=1\",\"turn\":true}", "\"ended\""},
    };
    CHECK(test, page_screens_start() && strip_tried(strip_shifts));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_another_page_says_where_it_differs(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/nights?try=1", "page01", "On this page only the menu differs. See the change on:", "Nothing differs"},
        {"/nights?try=1", "page01", "\"context\":{\"to\":\"/shifts?try=1\"}", "\u00b7 New"},
        {"/nights?try=2", "page01", "Earlier nights \u00b7 Changed", "\"_try__here\""},
        {"/shifts?try=2", "page01", "Nothing differs on this page. It differs on:", "\u00b7 Changed"},
        {"/shifts?try=2", "page01", "\"context\":{\"to\":\"/nights?try=2\"}", ", changed\""},
        {"/shifts?try=3", "page01", "No page shows this block yet. In this try it stands at the end of every page.", "\"ended\""},
        {"/shifts?try=3", "page01", "Late nights as a list", "\"_try__way0\""},
        {"/shifts?try=3.before", "page01", "No page shows this block yet.", "\"text\":\"Late nights as a list\""},
    };
    CHECK(test, page_screens_start() && strip_tried(strip_shifts));
    CHECK_EQ_STR(test, page_screens_try_nights("earlier_nights", "Earlier nights", "basic") ? "tried" : keys_kit_reply, "tried");
    CHECK_EQ_STR(test, page_screens_try_nights("late_nights", "Late nights", "basic") ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_an_older_number_cannot_be_kept_and_the_way_out_is_said(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/shifts?try=1", "page01", "Somebody has changed this page since. Ask Claude to make the try again.", "\"screens.keep\""},
        {"/shifts?try=1", "page01", "\"name\":\"screens.drop\",\"context\":{\"number\":\"1\"}", "\"ended\""},
        {"/shifts?try=1", "page01", "{\"text\":\"The page is called \\\"Working times\\\", before \\\"Later\\\".\"}", "before \\\"My shifts\\\""},
        {"/shifts?try=1", "page01", "\"_try__before\"", "\"_try__keep\""},
    };
    CHECK(test, page_screens_start() && strip_tried(strip_shifts) && strip_tried(strip_later) && page_screens_keep(2));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_try_that_ended_is_said_and_leaves_no_trace(ctest_t *test) {
    static const page_screens_look_case kept[] = {
        {"/shifts?try=1", "page01", "\"ended\":\"This try was kept. You see what everybody has now.\"", "\"_try\""},
        {"/shifts?try=1", "page02", "\"ended\":\"This try is not here any more, or it is not yours. You see what everybody has now.\"", "was kept"},
    };
    static const page_screens_look_case dropped[] = {
        {"/shifts?try=2", "page01", "\"ended\":\"This try is not here any more, or it is not yours. You see what everybody has now.\"", "\"_try\""},
        {"/shifts", "page01", "Working times", "\"ended\""},
    };
    CHECK(test, page_screens_start() && strip_tried(strip_shifts) && page_screens_keep(1));
    page_screens_all(test, kept, sizeof kept / sizeof kept[0]);
    CHECK_EQ_STR(test, page_screens_change("page", "shifts", strip_later, 1) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, page_screens_call("\"action\":\"drop\",\"number\":2"));
    page_screens_all(test, dropped, sizeof dropped / sizeof dropped[0]);
}

static bool strip_mark(const char *token, char kept[STRIP_PRESS_BYTES]) {
    clubd_kit_sim.client_count = 0;
    if (page_kit_get("/look?mark", token) != 200 || strlen(page_kit_reply) >= STRIP_PRESS_BYTES) return false;
    memcpy(kept, page_kit_reply, strlen(page_kit_reply) + 1);
    return true;
}

static bool strip_marks(char owner[STRIP_PRESS_BYTES], char other[STRIP_PRESS_BYTES]) {
    return strip_mark("page01", owner) && strip_mark("page02", other);
}

static void t_an_open_page_of_an_owner_learns_of_every_try(ctest_t *test) {
    static char owner[3][STRIP_PRESS_BYTES];
    static char other[2][STRIP_PRESS_BYTES];
    CHECK(test, page_screens_start());
    CHECK(test, strip_marks(owner[0], other[0]));
    CHECK(test, strip_tried(strip_shifts));
    CHECK(test, strip_mark("page01", owner[1]));
    CHECK(test, page_screens_call("\"action\":\"drop\",\"number\":1"));
    CHECK(test, strip_marks(owner[2], other[1]));
    CHECK(test, strcmp(owner[0], owner[1]) != 0);
    CHECK(test, strcmp(owner[1], owner[2]) != 0);
    CHECK_EQ_STR(test, other[0], other[1]);
}

static const screenbook_book *strip_book(void) {
    uint32_t bytes = 0;
    const screenbook_book *book = hostsim_state(&clubd_kit_sim, CLUB_SCREENS, screenbook_state_name, &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool strip_waits(uint32_t number) {
    screenbook_found found;
    return strip_book() != NULL && screenbook_a_version(strip_book(), number, &found);
}

static bool strip_drop_asked(const char *token) {
    static const char press[] = "{\"tap\":\"screens.drop\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
    return page_ask_send(press, token) == 200 && page_ask_read_number(page_ask_number);
}

static void t_an_owner_throws_a_try_away_after_one_question(ctest_t *test) {
    CHECK(test, page_screens_start() && strip_tried(strip_shifts));
    CHECK_EQ_STR(test, strip_drop_asked("page01") ? "asked" : page_kit_reply, "asked");
    CHECK(test, page_kit_says("\"lines\":[],\"more\":[\"This try of the page \\\"Working times\\\" goes away for good. "
                              "What everybody sees now stays as it is.\","
                              "\"Why: A test\"]"));
    CHECK(test, strip_waits(1));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("{\"outcome\":\"done\""));
    CHECK(test, !strip_waits(1));
    CHECK(test, page_screens_shows("/shifts", "page02", "My shifts"));
}

static void t_nobody_else_throws_a_try_away(ctest_t *test) {
    CHECK(test, page_screens_start() && strip_tried(strip_shifts));
    CHECK(test, !strip_drop_asked("page02"));
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK(test, strip_waits(1));
}

static void t_what_does_not_wait_is_not_thrown_away(ctest_t *test) {
    CHECK(test, page_screens_start() && strip_tried(strip_shifts));
    CHECK(test, page_screens_keep(1));
    CHECK_EQ_STR(test, page_screens_change("page", "shifts", strip_later, 1) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, page_screens_call("\"action\":\"keep\",\"number\":2,\"confirm\":true,\"seen\":1"));
    CHECK(test, !strip_drop_asked("page01"));
    CHECK(test, page_kit_says("This try does not wait any more"));
    CHECK(test, strip_waits(1));
}

CTEST_SUITE("page_screens_strip", {"the_list_is_worked_out_from_the_two_documents", t_the_list_is_worked_out_from_the_two_documents},
            {"before_is_what_stands_in_the_page_and_in_the_menu", t_before_is_what_stands_in_the_page_and_in_the_menu},
            {"another_page_says_where_it_differs", t_another_page_says_where_it_differs},
            {"an_older_number_cannot_be_kept_and_the_way_out_is_said", t_an_older_number_cannot_be_kept_and_the_way_out_is_said},
            {"a_try_that_ended_is_said_and_leaves_no_trace", t_a_try_that_ended_is_said_and_leaves_no_trace},
            {"an_open_page_of_an_owner_learns_of_every_try", t_an_open_page_of_an_owner_learns_of_every_try},
            {"an_owner_throws_a_try_away_after_one_question", t_an_owner_throws_a_try_away_after_one_question},
            {"nobody_else_throws_a_try_away", t_nobody_else_throws_a_try_away},
            {"what_does_not_wait_is_not_thrown_away", t_what_does_not_wait_is_not_thrown_away})
