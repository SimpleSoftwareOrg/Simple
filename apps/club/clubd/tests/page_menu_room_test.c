#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"

enum { ROOM_TEXT = 512, ROOM_WORDS = 32, ROOM_PRESS = 128, ROOM_KEPT = 7, ROOM_LAST = 8, ROOM_OVER = 9, ROOM_MORE = 10 };

static const char room_full[] = "menu: all 15 places are taken, so take another page out of the menu first or leave 'menu' out.";

static bool room_try(uint32_t number) {
    char name[ROOM_WORDS];
    static char document[ROOM_TEXT];
    (void)snprintf(name, sizeof name, "own%u", (unsigned)number);
    (void)snprintf(document, sizeof document,
                   "{\"name\":\"%s\",\"title\":\"Own %u.\",\"address\":\"/own/%s\",\"need\":[\"basic\"],\"menu\":{\"place\":%u,\"icon\":\"event\"},"
                   "\"blocks\":[{\"block\":\"month\"}]}", name, (unsigned)number, name, (unsigned)(number + 10));
    return page_screens_try("page", name, document);
}

static bool room_keep(uint32_t number) {
    char press[ROOM_PRESS];
    (void)snprintf(press, sizeof press, "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"%u\"},\"number\":\"%032u\"}", (unsigned)number, (unsigned)number);
    if (page_ask_send(press, "page01") != 200 || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_yes(page_ask_number, "page01") == 200 && page_kit_says("\"outcome\":\"done\"");
}

static uint32_t room_in_menu(uint32_t count) {
    uint32_t found = 0;
    if (!page_screens_shows("/menu", "page01", "\"route\":\"/nights\"")) return 0;
    for (uint32_t number = 1; number <= count; number++) {
        char words[ROOM_WORDS];
        (void)snprintf(words, sizeof words, "Own %u.", (unsigned)number);
        found += page_kit_says(words) ? 1 : 0;
    }
    return found;
}

static const char *room_refused(bool taken, const char *reply) {
    if (taken) return "taken";
    return strstr(reply, room_full) != NULL ? "" : reply;
}

static const char *room_filled(void) {
    bool good = page_ask_start("PAGE_BLOCKS=on\nPAGE_PRESS=screens\n");
    for (uint32_t number = 1; good && number <= ROOM_KEPT; number++) good = room_try(number) && room_keep(number);
    return good ? "" : page_kit_reply;
}

static void t_every_page_that_is_taken_stands_in_the_menu(ctest_t *test) {
    CHECK_EQ_STR(test, room_filled(), "");
    CHECK(test, room_try(ROOM_LAST) && room_try(ROOM_OVER));
    CHECK(test, room_keep(ROOM_LAST));
    CHECK_EQ_U64(test, room_in_menu(ROOM_MORE), ROOM_LAST);
    CHECK_EQ_STR(test, room_refused(room_keep(ROOM_OVER), page_kit_reply), "");
    CHECK_EQ_STR(test, room_refused(room_try(ROOM_MORE), keys_kit_reply), "");
    CHECK_EQ_U64(test, room_in_menu(ROOM_MORE), ROOM_LAST);
}

CTEST_SUITE("clubd_page_menu_room", {"every_page_that_is_taken_stands_in_the_menu", t_every_page_that_is_taken_stands_in_the_menu})
