#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { SCREENS_ARGUMENT_BYTES = 3072 };

#define SCREENS_NIGHTS_BLOCK(name, title)                                                                                                   \
    "{\"name\":\"" name "\",\"title\":\"" title "\",\"says\":\"Nights to come\",\"need\":[\"basic\"],"                                      \
    "\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"                                       \
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"head\",\"list\"]},"                                            \
    "{\"id\":\"head\",\"component\":\"Text\",\"text\":\"" title " as a list\"},"                                                            \
    "{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"line\"}},"        \
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}}]}"

static const char screens_changed[] = SCREENS_NIGHTS_BLOCK("earlier_nights", "Three nights");
static const char screens_new[] = SCREENS_NIGHTS_BLOCK("short_nights", "Short nights");
static const char screens_sum[] = "{\"name\":\"door_sum\",\"title\":\"Door sum\",\"says\":\"The bank\",\"need\":[\"owner\"],"
                                  "\"sources\":[{\"name\":\"bank\",\"read\":\"money.bank\"}],"
                                  "\"document\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Only for owners\"}]}";
static const char screens_page[] = "{\"name\":\"overview\",\"title\":\"Overview\",\"address\":\"/own/overview\",\"says\":\"What comes\","
                                   "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"calendarToday\"},"
                                   "\"blocks\":[{\"block\":\"short_nights\"},{\"block\":\"coming\"}]}";

static bool screens_call(const char *arguments) {
    return keys_kit_call("page01", "screens", arguments);
}

static bool screens_try(const char *kind, const char *name, const char *document) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments,
                           "\"action\":\"try\",\"kind\":\"%s\",\"name\":\"%s\",\"reason\":\"A test\",\"made_from\":0,\"document\":%s", kind, name, document);
    return written > 0 && (size_t)written < sizeof arguments && screens_call(arguments);
}

static bool screens_keep(uint32_t number) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"keep\",\"number\":%u,\"confirm\":true,\"seen\":0", (unsigned)number);
    return written > 0 && (size_t)written < sizeof arguments && screens_call(arguments);
}

static bool screens_start(void) {
    bool good = page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club();
    for (uint32_t index = 0; !good && index < hostsim_line_count(&clubd_kit_sim); index++) {
        (void)fprintf(stderr, "LINE %s\n", hostsim_line_at(&clubd_kit_sim, index)->text);
    }
    return good;
}

static bool screens_shows(const char *address, const char *token, const char *words) {
    static char target[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=1280&line=80", address);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200 && page_kit_says(words);
}

static void t_a_kept_block_takes_the_place_of_the_built_in_one(ctest_t *test) {
    CHECK(test, screens_start());
    CHECK(test, screens_shows("/nights", "page02", "Earlier nights"));
    CHECK(test, screens_try("block", "earlier_nights", screens_changed));
    CHECK(test, screens_shows("/nights", "page02", "Earlier nights") && !page_kit_says("Three nights"));
    CHECK(test, screens_keep(1));
    CHECK(test, screens_shows("/nights", "page02", "Three nights as a list") && !page_kit_says("Earlier nights"));
    CHECK(test, !page_kit_says("not kept"));
    CHECK(test, screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\""));
    CHECK(test, screens_shows("/nights", "page02", "Earlier nights") && !page_kit_says("Three nights"));
}

static void t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else(ctest_t *test) {
    CHECK(test, screens_start());
    CHECK(test, screens_try("block", "earlier_nights", screens_changed));
    CHECK(test, screens_shows("/nights?try=1", "page01", "Three nights as a list"));
    CHECK(test, page_kit_says("not kept. Only you and the owners see it here.") && page_kit_says("screens.keep.1"));
    CHECK(test, screens_shows("/nights?try=1", "page02", "This try is not here, or it is not yours."));
    CHECK(test, page_kit_says("Earlier nights") && !page_kit_says("Three nights") && !page_kit_says("screens.keep"));
    CHECK(test, screens_shows("/nights", "page01", "Earlier nights") && !page_kit_says("Three nights"));
}

static void t_a_new_page_with_a_new_block_opens_at_its_address(ctest_t *test) {
    CHECK(test, screens_start());
    CHECK(test, screens_try("block", "short_nights", screens_new) && screens_keep(1));
    CHECK(test, screens_try("page", "overview", screens_page));
    CHECK(test, !screens_keep(2));
    CHECK(test, strstr(keys_kit_reply, "needs an owner's own yes") != NULL);
    CHECK(test, screens_shows("/own/overview?try=2", "page01", "Short nights as a list"));
    CHECK(test, page_kit_says("This is a try of the page") && page_kit_says("screens.keep.2") && page_kit_says("Overview"));
    CHECK(test, screens_shows("/own/overview?try=2", "page02", "There is no such page for you.") && !page_kit_says("Short nights"));
    CHECK(test, screens_shows("/own/overview", "page01", "There is no such page for you."));
}

static void t_a_block_of_owners_never_reaches_a_colleague(ctest_t *test) {
    static const char page[] = "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"says\":\"The month and every night\","
                               "\"need\":[\"basic\"],\"menu\":{\"place\":2,\"icon\":\"calendarToday\"},"
                               "\"blocks\":[{\"block\":\"earlier_nights\"},{\"block\":\"door_sum\"}]}";
    CHECK(test, screens_start());
    CHECK(test, screens_try("block", "door_sum", screens_sum) && screens_keep(1));
    CHECK(test, screens_try("page", "nights", page) && screens_keep(2));
    CHECK(test, screens_shows("/nights", "page01", "Only for owners"));
    CHECK(test, screens_shows("/nights", "page02", "Earlier nights"));
    CHECK(test, !page_kit_says("Only for owners") && !page_kit_says("Door sum") && !page_kit_says("door_sum"));
}

static void t_a_block_that_is_gone_leaves_the_page_standing(ctest_t *test) {
    static const char page[] = "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"says\":\"The month and every night\","
                               "\"need\":[\"basic\"],\"menu\":{\"place\":2,\"icon\":\"calendarToday\"},"
                               "\"blocks\":[{\"block\":\"short_nights\"},{\"block\":\"earlier_nights\"}]}";
    CHECK(test, screens_start());
    CHECK(test, screens_try("block", "short_nights", screens_new) && screens_keep(1));
    CHECK(test, screens_try("page", "nights", page) && screens_keep(2));
    CHECK(test, screens_shows("/nights", "page02", "Short nights as a list"));
    CHECK(test, screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"short_nights\""));
    CHECK(test, screens_shows("/nights", "page02", "Earlier nights") && !page_kit_says("Short nights as a list"));
}

CTEST_SUITE("page_screens",
            {"a_kept_block_takes_the_place_of_the_built_in_one", t_a_kept_block_takes_the_place_of_the_built_in_one},
            {"a_try_is_shown_to_owners_with_a_line_and_to_nobody_else", t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else},
            {"a_new_page_with_a_new_block_opens_at_its_address", t_a_new_page_with_a_new_block_opens_at_its_address},
            {"a_block_of_owners_never_reaches_a_colleague", t_a_block_of_owners_never_reaches_a_colleague},
            {"a_block_that_is_gone_leaves_the_page_standing", t_a_block_that_is_gone_leaves_the_page_standing}, )
