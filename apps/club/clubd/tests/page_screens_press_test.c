#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"

static const char press_lines[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens\n";
static const char press_try[] =
    "\"action\":\"try\",\"kind\":\"page\",\"name\":\"to_order\",\"reason\":\"One list to order from\",\"made_from\":0,\"document\":{\"name\":"
    "\"to_order\",\"title\":\"To order\",\"address\":\"/to-order\",\"need\":[\"basic\"],\"menu\":{\"place\":8,\"icon\":\"localBar\"},"
    "\"blocks\":[{\"block\":\"coming\"}]}";
static const char press_keep[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";

static bool press_shows(const char *target, const char *token, const char *words) {
    clubd_kit_sim.client_count = 0;
    return page_kit_get(target, token) == 200 && page_kit_says(words);
}

static void t_a_new_page_kept_by_a_press_opens_for_everybody_who_may(ctest_t *test) {
    static const char page[] = "/look?at=/to-order&wide=1280&line=80";
    CHECK(test, page_ask_start(press_lines));
    CHECK(test, keys_kit_call("caller01", "screens", press_try));
    CHECK(test, press_shows(page, "page02", "There is no such page for you."));
    CHECK_EQ_U64(test, page_ask_send(press_keep, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, press_shows(page, "page02", "To order"));
    CHECK(test, !page_kit_says("There is no such page for you."));
    CHECK(test, press_shows("/look?at=/&wide=1280&line=80", "page02", "/to-order"));
}

CTEST_SUITE("page_screens_press",
            {"a_new_page_kept_by_a_press_opens_for_everybody_who_may", t_a_new_page_kept_by_a_press_opens_for_everybody_who_may})
