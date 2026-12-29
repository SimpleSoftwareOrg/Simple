#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_screens.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { SCREENS_ARGUMENT_BYTES = 3072 };

static const char screens_nights_form[] =
    "{\"name\":\"%s\",\"title\":\"%s\",\"says\":\"Nights to come\",\"need\":[\"basic\"],"
    "\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"head\",\"list\"]},"
    "{\"id\":\"head\",\"component\":\"Text\",\"text\":\"%s as a list\"},"
    "{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}}]}";
static const char screens_sum[] = "{\"name\":\"door_sum\",\"title\":\"Door sum\",\"says\":\"The bank\",\"need\":[\"owner\"],"
                                  "\"sources\":[{\"name\":\"bank\",\"read\":\"money.bank\"}],"
                                  "\"document\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Only for owners\"}]}";
static const char screens_page[] = "{\"name\":\"overview\",\"title\":\"Overview\",\"address\":\"/own/overview\",\"says\":\"What comes\","
                                   "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"calendarToday\"},"
                                   "\"blocks\":[{\"block\":\"short_nights\"},{\"block\":\"coming\"}]}";

typedef struct screens_look_case {
    const char *address;
    const char *token;
    const char *shown;
    const char *hidden;
} screens_look_case;

static bool screens_call(const char *arguments) {
    return keys_kit_call("caller01", "screens", arguments);
}

static bool screens_try(const char *kind, const char *name, const char *document) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments,
                           "\"action\":\"try\",\"kind\":\"%s\",\"name\":\"%s\",\"reason\":\"A test\",\"made_from\":0,\"document\":%s", kind, name, document);
    return written > 0 && (size_t)written < sizeof arguments && screens_call(arguments);
}

static bool screens_try_nights(const char *name, const char *title) {
    static char document[SCREENS_ARGUMENT_BYTES / 2];
    int written = snprintf(document, sizeof document, screens_nights_form, name, title, title);
    return written > 0 && (size_t)written < sizeof document && screens_try("block", name, document);
}

static bool screens_keep(uint32_t number) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"keep\",\"number\":%u,\"confirm\":true,\"seen\":0", (unsigned)number);
    return written > 0 && (size_t)written < sizeof arguments && screens_call(arguments);
}

static bool screens_start(void) {
    return page_kit_start("PAGE_BLOCKS=on\nPAGE_PRESS=screens\n") && page_kit_club();
}

static bool screens_shows(const char *address, const char *token, const char *words) {
    static char target[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=1280&line=80", address);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200 && page_kit_says(words);
}

static void screens_all(ctest_t *test, const screens_look_case *looks, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screens_shows(looks[index].address, looks[index].token, looks[index].shown) ? "" : looks[index].shown, "");
        CHECK_EQ_STR(test, page_kit_says(looks[index].hidden) ? looks[index].hidden : "", "");
    }
}

static void t_a_kept_block_takes_the_place_of_the_built_in_one(ctest_t *test) {
    static const screens_look_case built_in[] = {{"/nights", "page02", "Earlier nights", "Three nights"}};
    static const screens_look_case kept[] = {{"/nights", "page02", "Three nights as a list", "Earlier nights"},
                                             {"/nights", "page01", "Three nights as a list", "not kept"}};
    CHECK(test, screens_start());
    CHECK_EQ_STR(test, screens_try_nights("earlier_nights", "Three nights") ? "tried" : keys_kit_reply, "tried");
    screens_all(test, built_in, 1);
    CHECK(test, screens_keep(1));
    screens_all(test, kept, sizeof kept / sizeof kept[0]);
    CHECK(test, screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\""));
    screens_all(test, built_in, 1);
}

static void t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else(ctest_t *test) {
    static const screens_look_case looks[] = {
        {"/nights%3Ftry%3D1", "page01", "Three nights as a list", "This try is not here"},
        {"/nights%3Ftry%3D1", "page01", "not kept. Only you and the owners see it here.", "This try is not here"},
        {"/nights%3Ftry%3D1", "page01", "screens.keep.1", "This try is not here"},
        {"/nights%3Ftry%3D1", "page02", "This try is not here, or it is not yours.", "Three nights"},
        {"/nights%3Ftry%3D1", "page02", "Earlier nights", "screens.keep"},
        {"/nights", "page01", "Earlier nights", "Three nights"},
    };
    CHECK(test, screens_start());
    CHECK_EQ_STR(test, screens_try_nights("earlier_nights", "Three nights") ? "tried" : keys_kit_reply, "tried");
    screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_new_page_with_a_new_block_opens_at_its_address(ctest_t *test) {
    static const screens_look_case looks[] = {
        {"/own/overview%3Ftry%3D2", "page01", "Short nights as a list", "There is no such page"},
        {"/own/overview%3Ftry%3D2", "page01", "This is a try of the page", "There is no such page"},
        {"/own/overview%3Ftry%3D2", "page01", "screens.keep.2", "There is no such page"},
        {"/own/overview%3Ftry%3D2", "page01", "Overview", "There is no such page"},
        {"/own/overview%3Ftry%3D2", "page02", "There is no such page for you.", "Short nights"},
        {"/own/overview", "page01", "There is no such page for you.", "Short nights"},
    };
    CHECK(test, screens_start());
    CHECK(test, screens_try_nights("short_nights", "Short nights"));
    CHECK(test, screens_keep(1));
    CHECK_EQ_STR(test, screens_try("page", "overview", screens_page) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, !screens_keep(2));
    CHECK(test, strstr(keys_kit_reply, "needs an owner's own yes") != NULL);
    screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static bool screens_kept_nights(const char *blocks) {
    static char page[SCREENS_ARGUMENT_BYTES / 2];
    int written = snprintf(page, sizeof page,
                           "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"says\":\"The month and every night\","
                           "\"need\":[\"basic\"],\"menu\":{\"place\":2,\"icon\":\"calendarToday\"},\"blocks\":[%s]}",
                           blocks);
    return written > 0 && (size_t)written < sizeof page && screens_try("page", "nights", page) && screens_keep(2);
}

static void t_a_block_of_owners_never_reaches_a_colleague(ctest_t *test) {
    static const screens_look_case looks[] = {
        {"/nights", "page01", "Only for owners", "There is no such page"},
        {"/nights", "page02", "Earlier nights", "Only for owners"},
        {"/nights", "page02", "Earlier nights", "Door sum"},
        {"/nights", "page02", "Earlier nights", "door_sum"},
    };
    CHECK(test, screens_start());
    CHECK_EQ_STR(test, screens_try("block", "door_sum", screens_sum) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, screens_keep(1));
    CHECK(test, screens_kept_nights("{\"block\":\"earlier_nights\"},{\"block\":\"door_sum\"}"));
    screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_block_that_is_gone_leaves_the_page_standing(ctest_t *test) {
    static const screens_look_case kept[] = {{"/nights", "page02", "Short nights as a list", "There is no such page"}};
    static const screens_look_case gone[] = {{"/nights", "page02", "Earlier nights", "Short nights as a list"}};
    CHECK(test, screens_start());
    CHECK(test, screens_try_nights("short_nights", "Short nights"));
    CHECK(test, screens_keep(1));
    CHECK(test, screens_kept_nights("{\"block\":\"short_nights\"},{\"block\":\"earlier_nights\"}"));
    screens_all(test, kept, 1);
    CHECK(test, screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"short_nights\""));
    screens_all(test, gone, 1);
}

static bool screens_spoil(uint8_t kind, const char *name, const char *word) {
    uint32_t bytes = 0;
    const screenbook_book *book = hostsim_state(&clubd_kit_sim, CLUB_SCREENS, screenbook_state_name, &bytes);
    const screenbook_name asked = {.kind = kind, .name = core_str_from_cstr(name), .whose = SCREENBOOK_THE_CLUB};
    screenbook_found found;
    if (book == NULL || bytes != sizeof *book || !screenbook_now(book, &asked, &found)) return false;
    size_t place = core_str_find(found.text, core_str_from_cstr(word));
    if (place == CORE_NPOS) return false;
    unsigned char *area = clubd_kit_sim.memory.host.area;
    area[(const unsigned char *)found.text.ptr - area + (ptrdiff_t)place] = 'x';
    return true;
}

static void t_a_kept_text_that_fits_no_more_falls_back(ctest_t *test) {
    static const screens_look_case kept[] = {{"/nights", "page02", "Three nights as a list", "Earlier nights"}};
    static const screens_look_case fallen[] = {
        {"/nights", "page02", "Earlier nights", "Three nights"},
        {"/nights", "page02", "Earlier nights", "does not fit this program"},
        {"/nights", "page01", "Earlier nights", "Three nights"},
        {"/nights", "page01", "does not fit this program any more", "Three nights"},
    };
    CHECK(test, screens_start());
    CHECK(test, screens_try_nights("earlier_nights", "Three nights"));
    CHECK(test, screens_keep(1));
    screens_all(test, kept, 1);
    CHECK(test, screens_spoil(SCREENBOOK_BLOCK, "earlier_nights", "calendar.upcoming"));
    screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

CTEST_SUITE("page_screens",
            {"a_kept_block_takes_the_place_of_the_built_in_one", t_a_kept_block_takes_the_place_of_the_built_in_one},
            {"a_try_is_shown_to_owners_with_a_line_and_to_nobody_else", t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else},
            {"a_new_page_with_a_new_block_opens_at_its_address", t_a_new_page_with_a_new_block_opens_at_its_address},
            {"a_block_of_owners_never_reaches_a_colleague", t_a_block_of_owners_never_reaches_a_colleague},
            {"a_kept_text_that_fits_no_more_falls_back", t_a_kept_text_that_fits_no_more_falls_back},
            {"a_block_that_is_gone_leaves_the_page_standing", t_a_block_that_is_gone_leaves_the_page_standing}, )
