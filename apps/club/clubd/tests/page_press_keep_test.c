#include <string.h>

#include "apps/club/app/club_screens.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

static const char KEEP_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens\n";
static const char KEEP_OFF[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow,money\n";
static const char KEEP_HEAD[] =
    "\"action\":\"try\",\"kind\":\"page\",\"name\":\"to_order\",\"reason\":\"One list to order from\",\"made_from\":0,\"document\":{\"name\":"
    "\"to_order\",\"title\":\"To order\",\"address\":\"/to-order\",\"need\":";
static const char KEEP_TAIL[] =
    ",\"menu\":{\"place\":8,\"icon\":\"localBar\"},"
    "\"blocks\":[{\"block\":\"categories\"}]}";
static const char KEEP_PRESS[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";

static const screenbook_book *keep_book(void) {
    uint32_t bytes = 0;
    const screenbook_book *book = hostsim_state(&clubd_kit_sim, CLUB_SCREENS, screenbook_state_name, &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static const screenbook_document *keep_page(void) {
    const screenbook_name name = {.name = core_str_from_cstr("to_order"), .whose = SCREENBOOK_THE_CLUB, .kind = SCREENBOOK_PAGE};
    return screenbook_document_of(keep_book(), &name);
}

static bool keep_nothing_stands(void) {
    const screenbook_document *page = keep_page();
    return keep_book() != NULL && (page == NULL || page->current == 0);
}

static bool keep_tried_for(const char *lines, const char *need) {
    static char arguments[1024];
    core_buf_t text;
    CORE_BUF_START(&text, arguments);
    core_buf_put_str(&text, core_str_from_cstr(KEEP_HEAD));
    core_buf_put_str(&text, core_str_from_cstr(need));
    core_buf_put_str(&text, core_str_from_cstr(KEEP_TAIL));
    return page_ask_start(lines) && keys_kit_call("caller01", "screens", core_buf_cstr(&text)) && strstr(keys_kit_reply, "Try 1 of the page to_order") != NULL;
}

static bool keep_tried(const char *lines) {
    return keep_tried_for(lines, "[\"basic\"]");
}

static bool keep_asked(void) {
    return keep_tried(KEEP_ON) && page_ask_send(KEEP_PRESS, "page01") == 200 && page_ask_read_number(page_ask_number);
}

static const char *keep_by_claude(const char *more) {
    static char arguments[512];
    core_buf_t text;
    CORE_BUF_START(&text, arguments);
    core_buf_put_str(&text, core_str_from_cstr("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0"));
    core_buf_put_str(&text, core_str_from_cstr(more));
    return keys_kit_call("caller01", "screens", core_buf_cstr(&text)) ? "it was done" : keys_kit_reply;
}

static void t_an_owner_is_asked_before_a_new_page_is_kept(ctest_t *test) {
    CHECK(test, keep_asked());
    CHECK(test, page_kit_says("\"title\":\"Keep for everybody?\",\"lines\":[\"Number: 1\"]"));
    CHECK(test, page_kit_says("\"more\":[\"Try 1 of the page to_order is new.\",\"Everybody on the list may open it and sees it so at once.\","
                              "\"Why: One list to order from\"]"));
    CHECK(test, keep_nothing_stands());
}

static void t_the_question_says_who_may_open_the_new_page(ctest_t *test) {
    static const char *const rows[][2] = {
        {"[\"own\"]", "\"Everybody on the list may open it and sees it so at once.\""},
        {"[\"owner\"]", "\"Only owners may open it. They see it so at once.\""},
        {"[\"stock 1\"]", "\"Nobody can open it yet, not even an owner: the right to see stock is not in use.\""},
        {"[\"stock 2\",\"till 1\"]", "\"Nobody can open it yet, not even an owner: the right to change stock and to see till is not in use.\""},
        {"[\"stock 1\",\"till 1\"],\"any\":true", "\"Nobody can open it yet, not even an owner: the right to see stock or to see till is not in use.\""},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, keep_tried_for(KEEP_ON, rows[index][0]));
        CHECK_EQ_U64(test, page_ask_send(KEEP_PRESS, "page01"), 200);
        CHECK(test, page_kit_says(rows[index][1]));
        CHECK(test, keep_nothing_stands());
    }
}

static void t_an_owner_keeps_a_new_page_by_a_press_and_only_once(ctest_t *test) {
    CHECK(test, keep_asked());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("{\"outcome\":\"done\""));
    const screenbook_document *page = keep_page();
    CHECK(test, page != NULL && page->current == 1 && page->step_count == 1 && page->steps[0].doer == SCREENBOOK_BY_HAND);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_send(KEEP_PRESS, "page01"), 200);
    CHECK(test, page_kit_says("This try does not wait any more"));
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

static void t_claude_never_keeps_a_new_page(ctest_t *test) {
    static const char *const strange[] = {",\"conn\":9223372036854775808", ",\"doer\":1", ",\"press\":true", ",\"by_hand\":true",
                                          ",\"ticket\":{\"conn\":9223372036854775808}"};
    CHECK(test, keep_tried(KEEP_ON));
    CHECK(test, strstr(keep_by_claude(""), "needs an owner's own yes") != NULL);
    for (size_t index = 0; index < sizeof strange / sizeof strange[0]; index++) {
        CHECK(test, strstr(keep_by_claude(strange[index]), "unknown argument") != NULL);
        CHECK(test, keep_nothing_stands());
    }
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_a_question_open_on_a_page_helps_no_other_way_in(ctest_t *test) {
    CHECK(test, keep_asked());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK(test, strstr(keep_by_claude(""), "needs an owner's own yes") != NULL);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK(test, keep_nothing_stands());
}

static void t_who_is_no_owner_keeps_nothing(ctest_t *test) {
    CHECK(test, keep_tried(KEEP_ON));
    CHECK_EQ_U64(test, page_ask_send(KEEP_PRESS, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(KEEP_PRESS, NULL), 401);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, keep_nothing_stands());
}

static void t_a_page_says_neither_confirm_nor_seen(ctest_t *test) {
    static const char *const refused[] = {
        "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\",\"confirm\":true},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\",\"seen\":\"0\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\",\"reason\":\"x\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"screens.try\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"screens.undo\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"};
    CHECK(test, keep_tried(KEEP_ON));
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_U64(test, page_ask_send(refused[index], "page01"), 200);
        CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    }
    CHECK(test, keep_tried(KEEP_OFF));
    CHECK_EQ_U64(test, page_ask_send(KEEP_PRESS, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    CHECK(test, keep_nothing_stands());
}

static void t_a_try_thrown_away_meanwhile_is_not_kept(ctest_t *test) {
    CHECK(test, keep_asked());
    CHECK(test, keys_kit_call("caller01", "screens", "\"action\":\"drop\",\"number\":1"));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("This try does not wait any more"));
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, keep_nothing_stands());
}

CTEST_SUITE("page_press_keep",
            {"an_owner_is_asked_before_a_new_page_is_kept", t_an_owner_is_asked_before_a_new_page_is_kept},
            {"the_question_says_who_may_open_the_new_page", t_the_question_says_who_may_open_the_new_page},
            {"an_owner_keeps_a_new_page_by_a_press_and_only_once", t_an_owner_keeps_a_new_page_by_a_press_and_only_once},
            {"claude_never_keeps_a_new_page", t_claude_never_keeps_a_new_page},
            {"a_question_open_on_a_page_helps_no_other_way_in", t_a_question_open_on_a_page_helps_no_other_way_in},
            {"who_is_no_owner_keeps_nothing", t_who_is_no_owner_keeps_nothing},
            {"a_page_says_neither_confirm_nor_seen", t_a_page_says_neither_confirm_nor_seen},
            {"a_try_thrown_away_meanwhile_is_not_kept", t_a_try_thrown_away_meanwhile_is_not_kept})
