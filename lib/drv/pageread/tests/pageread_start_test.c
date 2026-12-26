#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"

static const char start_url[] = "file:///config/start.html";
static const char start_name[] = "Open the job page";
static const char start_link[] =
    "{\"role\":\"link\",\"name\":\"Open the job page\",\"box\":[10,60,120,20],\"enabled\":true,"
    "\"to\":\"https://form.test.example/new\"}\n";

static kit_ask start_question(void) {
    kit_ask ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_LINK, start_name);
    ask.host = NULL;
    ask.path = NULL;
    ask.link_host = "form.test.example";
    ask.link_path = "/new";
    ask.on_start_page = true;
    return ask;
}

static const char *start_link_to(const char *address) {
    static char line[512];
    strcpy(line, "{\"role\":\"link\",\"name\":\"Open the job page\",\"box\":[10,60,120,20],\"enabled\":true,\"to\":\"");
    strcat(line, address);
    strcat(line, "\"}\n");
    return line;
}

static void start_begin(ctest_t *test) {
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    CHECK(test, pageread_kit_run());
}

static void t_the_link_of_the_start_page_is_found(ctest_t *test) {
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_YES);
    CHECK_EQ_U64(test, pageread_kit_last()->point_x, 70u);
    CHECK_EQ_U64(test, pageread_kit_last()->point_y, 70u);
    CHECK(test, strstr(readsim_last_question(&pageread_kit.reader), " links\n") != NULL);
}

static void t_only_that_one_address_is_the_start_page(ctest_t *test) {
    static const char *const others[] = {
        "file:///config/start.html?a=1", "file:///config/start.html#a", "file:///config/start.htm", "file:///config/start.html/",
        "file:///config/../config/start.html", "file:///media/start.html", "file://host/config/start.html", "FILE:///config/start.html",
        "file:/config/start.html", "https://form.test.example/config/start.html", "https://form.test.example/new", "about:blank",
    };
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    for (uint32_t idx = 0; idx < sizeof others / sizeof others[0]; idx++) {
        CHECK_EQ_U64(test, pageread_kit_judge(&ask, others[idx], start_link), PAGEREAD_WRONG_ADDRESS);
    }
}

static void t_the_link_leads_to_the_whole_address_or_nowhere(ctest_t *test) {
    static const char *const others[] = {
        "https://form.test.example/new/", "https://form.test.example/new/more", "https://form.test.example/ne",
        "https://form.test.example/New", "https://form.test.example", "https://other.test.example/new",
        "https://www.form.test.example/new",
    };
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    for (uint32_t idx = 0; idx < sizeof others / sizeof others[0]; idx++) {
        CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link_to(others[idx])), PAGEREAD_WRONG_ADDRESS);
    }
    ask.link_path = "/new/";
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link_to("https://form.test.example/new/more")), PAGEREAD_WRONG_ADDRESS);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link_to("https://form.test.example/new/")), PAGEREAD_YES);
}

static void t_two_links_or_none_are_no_start_page(ctest_t *test) {
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, pageread_kit_page(start_link, start_link, NULL)), PAGEREAD_SEVERAL);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, pageread_kit_item("heading", "Desk", "10,10,80,20", "")), PAGEREAD_NONE);
}

static void t_another_question_may_not_name_the_start_page(ctest_t *test) {
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    ask.role = PAGETREE_ROLE_BUTTON;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_BAD_REQUEST);
    ask = start_question();
    ask.kind = PAGEREAD_KIND_SCREEN;
    ask.mark = start_name;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_BAD_REQUEST);
    ask = start_question();
    ask.link_host = NULL;
    ask.link_path = NULL;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_BAD_REQUEST);
    ask = start_question();
    ask.host = "form.test.example";
    ask.path = "/new";
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_BAD_REQUEST);
}

static void t_without_the_flag_no_file_is_a_page(ctest_t *test) {
    static kit_ask ask;
    start_begin(test);
    ask = start_question();
    ask.on_start_page = false;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_BAD_REQUEST);
    ask.host = "config";
    ask.path = "/start.html";
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, start_url, start_link), PAGEREAD_WRONG_ADDRESS);
}

CTEST_SUITE("pageread_start",
            {"the_link_of_the_start_page_is_found", t_the_link_of_the_start_page_is_found},
            {"only_that_one_address_is_the_start_page", t_only_that_one_address_is_the_start_page},
            {"the_link_leads_to_the_whole_address_or_nowhere", t_the_link_leads_to_the_whole_address_or_nowhere},
            {"two_links_or_none_are_no_start_page", t_two_links_or_none_are_no_start_page},
            {"another_question_may_not_name_the_start_page", t_another_question_may_not_name_the_start_page},
            {"without_the_flag_no_file_is_a_page", t_without_the_flag_no_file_is_a_page})
