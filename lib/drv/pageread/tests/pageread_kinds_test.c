#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"


static const char url[] = "https://form.test.example/new";
static const char enabled[] = ",\"enabled\":true";
static const char mark_link[] = "{\"role\":\"link\",\"name\":\"My page\",\"box\":[10,10,80,20],\"enabled\":true}\n";
static const char send_button[] =
    "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,300,80,40],\"enabled\":true}\n";

static void kinds_start(ctest_t *test) {
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    CHECK(test, pageread_kit_run());
}

static kit_ask kinds_screen(void) {
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_SCREEN, 0u, NULL);
    ask.mark_role = PAGETREE_ROLE_LINK;
    ask.mark = "My page";
    ask.items[0] = (kit_part){PAGETREE_ROLE_BUTTON, "Send"};
    return ask;
}

static void kinds_screen_outcomes(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = kinds_screen();
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, NULL)), PAGEREAD_YES);
    CHECK(test, strncmp(readsim_last_question(&pageread_kit.reader), "read ", 5u) == 0);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, send_button), PAGEREAD_UNMARKED);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, mark_link), PAGEREAD_NONE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, send_button)), PAGEREAD_SEVERAL);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, "https://other.test.example/new",
        pageread_kit_page(mark_link, send_button, NULL)),
                 PAGEREAD_WRONG_ADDRESS);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, "https://form.test.example/newer",
        pageread_kit_page(mark_link, send_button, NULL)),
                 PAGEREAD_WRONG_ADDRESS);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, pageread_kit_item("password", "Word", "1,1,9,9", enabled))),
                 PAGEREAD_SIGN_IN);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, "https://form.test.example/login",
                                          pageread_kit_item("password", "Word", "1,1,9,9", enabled)), PAGEREAD_SIGN_IN);
}

static void kinds_screen_blockers(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = kinds_screen();
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, pageread_kit_item("text", "Security check", "1,1,9,9", ""))),
                 PAGEREAD_CHALLENGE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, pageread_kit_item("dialog", "Note", "1,1,9,9", ""))),
                 PAGEREAD_UNUSABLE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, pageread_kit_item("frame", "", "600,600,90,90",
                                                                     ",\"host\":\"map.test.example\""))),
                 PAGEREAD_UNUSABLE);
    ask.frame = "map.test.example";
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(mark_link, send_button, pageread_kit_item("frame", "", "600,600,90,90",
                                                                     ",\"host\":\"map.test.example\""))),
                 PAGEREAD_YES);
}

static void kinds_locate_outcomes(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_BUTTON, "Send");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, send_button), PAGEREAD_YES);
    CHECK_EQ_U64(test, pageread_kit_last()->point_x, 140u);
    CHECK_EQ_U64(test, pageread_kit_last()->point_y, 320u);
    CHECK_EQ_I64(test, pageread_kit_last()->box_left, 100);
    CHECK_EQ_I64(test, pageread_kit_last()->box_top, 300);
    CHECK_EQ_I64(test, pageread_kit_last()->box_width, 80);
    CHECK_EQ_I64(test, pageread_kit_last()->box_height, 40);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "100,900,80,40", enabled)), PAGEREAD_BELOW);
    CHECK_EQ_I64(test, pageread_kit_last()->box_top, 900);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, ""), PAGEREAD_NONE);
    CHECK_EQ_I64(test, pageread_kit_last()->box_top, 0);
    CHECK_EQ_I64(test, pageread_kit_last()->box_width, 0);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "100,-90,80,40", enabled)), PAGEREAD_ABOVE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "100,780,80,40", enabled)), PAGEREAD_BELOW);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "100,-9,80,40", enabled)), PAGEREAD_ABOVE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "1500,9,80,40", enabled)), PAGEREAD_UNUSABLE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("button", "Send", "100,300,80,40", "")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, mark_link), PAGEREAD_NONE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(send_button, send_button, NULL)), PAGEREAD_SEVERAL);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url,
        pageread_kit_page(send_button, pageread_kit_item("button", "x", "90,290,200,90", enabled), NULL)), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->point_x, 140u);
}

static void kinds_number(char *page, uint32_t value) {
    char number[11] = {0};
    size_t place = sizeof number - 1u;
    do {
        number[--place] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    strcat(page, number + place);
}

static uint8_t kinds_at(const kit_ask *ask, const char *header_more, const char *item) {
    static char page[1024];
    static uint64_t request_num = 900u;
    request_num++;
    if (!pageread_kit_ask_now(ask, request_num)) {
        return 0u;
    }
    strcpy(page, "{\"page\":2,\"ask\":");
    kinds_number(page, pageread_kit_number());
    strcat(page, ",\"url\":\"https://form.test.example/new\",\"items\":1");
    strcat(page, header_more);
    strcat(page, "}\n");
    strcat(page, item);
    strcat(page, "{\"end\":1}\n");
    (void)readsim_say_text(&pageread_kit.reader, page);
    pageread_kit_turn();
    (void)pageread_kit_run();
    const pageread_done *last = pageread_kit_last();
    return last != NULL && last->request_num == request_num ? last->outcome : 0u;
}

static void kinds_locate_at_point(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_BUTTON, "Send");
    ask.has_at = true;
    ask.at_x = 140u;
    ask.at_y = 320u;
    CHECK_EQ_U64(test, kinds_at(&ask, ",\"at\":[140,320]", pageread_kit_item("button", "Send", "100,300,80,40",
                                                               ",\"enabled\":true,\"hit\":true")), PAGEREAD_YES);
    CHECK(test, strstr(readsim_last_question(&pageread_kit.reader), " at 140 320\n") != NULL);
    CHECK_EQ_U64(test, kinds_at(&ask, ",\"at\":[140,320]", send_button), PAGEREAD_NO);
    CHECK_EQ_U64(test, kinds_at(&ask, "", send_button), PAGEREAD_NO);
    CHECK_EQ_U64(test, kinds_at(&ask, ",\"at\":[140,320]", pageread_kit_item("button", "Send", "101,300,80,40",
                                                               ",\"enabled\":true,\"hit\":true")), PAGEREAD_NO);
    CHECK_EQ_U64(test, kinds_at(&ask, ",\"at\":[140,321]",
                                pageread_kit_item("button", "Send", "100,301,80,40",
                                                  ",\"enabled\":true,\"hit\":true")),
                 PAGEREAD_NO);
    static kit_ask word;
    word = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_PASSWORD, "Word");
    CHECK_EQ_U64(test, pageread_kit_judge(&word, url, pageread_kit_item("password", "Word", "1,1,9,9", enabled)),
                 PAGEREAD_BAD_REQUEST);
}

static void kinds_locate_link(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_LINK, "Open");
    ask.link_host = "form.test.example";
    ask.link_path = "/event/";
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("link", "Open", "10,10,80,20",
                                                          ",\"enabled\":true,\"to\":\"https://form.test.example/event/1\"")),
                 PAGEREAD_YES);
    CHECK(test, strstr(readsim_last_question(&pageread_kit.reader), " links\n") != NULL);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("link", "Open", "10,10,80,20",
                                                          ",\"enabled\":true,\"to\":\"https://other.test.example/event/1\"")),
                 PAGEREAD_WRONG_ADDRESS);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("link", "Open", "10,10,80,20", enabled)),
                 PAGEREAD_WRONG_ADDRESS);
}

static void kinds_ready_outcomes(ctest_t *test) {
    kinds_start(test);
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_READY, PAGETREE_ROLE_ENTRY, "Title");
    const char *ready = pageread_kit_item("entry", "Title", "9,9,200,30",
                             ",\"enabled\":true,\"focused\":true,\"editable\":true,\"text\":\"\"");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, ready), PAGEREAD_YES);
    CHECK(test, strstr(readsim_last_question(&pageread_kit.reader), " [\"Title\"]\n") != NULL);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("entry", "Title", "9,9,200,30",
                                                          ",\"enabled\":true,\"editable\":true,\"text\":\"\"")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("entry", "Title", "9,9,200,30",
                                                          ",\"enabled\":true,\"focused\":true,\"editable\":true,\"text\":\"a\"")),
                 PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_item("entry", "Title", "9,9,200,30",
                                                          ",\"enabled\":true,\"focused\":true,\"editable\":true")),
                 PAGEREAD_UNUSABLE);
}

static void kinds_checked_outcomes(ctest_t *test) {
    kinds_start(test);
    static kit_ask box;
    box = pageread_kit_question(PAGEREAD_KIND_CHECKED, PAGETREE_ROLE_CHECK, "Public");
    CHECK_EQ_U64(test, pageread_kit_judge(&box, url, pageread_kit_item("check", "Public", "9,9,20,20",
                                                          ",\"enabled\":true,\"checked\":true")), PAGEREAD_YES);
    CHECK_EQ_U64(test, pageread_kit_judge(&box, url, pageread_kit_item("check", "Public", "9,9,20,20",
                                                          ",\"enabled\":true,\"checked\":false")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_judge(&box, url, pageread_kit_item("check", "Public", "9,9,20,20", enabled)),
                 PAGEREAD_UNUSABLE);
    static kit_ask option;
    option = pageread_kit_question(PAGEREAD_KIND_CHECKED, PAGETREE_ROLE_OPTION, "Party");
    CHECK_EQ_U64(test, pageread_kit_judge(&option, url, pageread_kit_item("option", "Party", "9,9,20,20",
                                                             ",\"enabled\":true,\"selected\":true")), PAGEREAD_YES);
}

CTEST_SUITE("pageread_kinds",
            {"kinds_screen_outcomes", kinds_screen_outcomes},
            {"kinds_screen_blockers", kinds_screen_blockers},
            {"kinds_locate_outcomes", kinds_locate_outcomes},
            {"kinds_locate_at_point", kinds_locate_at_point},
            {"kinds_locate_link", kinds_locate_link},
            {"kinds_ready_outcomes", kinds_ready_outcomes},
            {"kinds_checked_outcomes", kinds_checked_outcomes})
