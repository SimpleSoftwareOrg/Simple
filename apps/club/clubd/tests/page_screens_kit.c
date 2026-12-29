#include "apps/club/clubd/tests/page_screens_kit.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_screens.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { SCREENS_ARGUMENT_BYTES = 3072 };

static const char screens_nights_form[] =
    "{\"name\":\"%s\",\"title\":\"%s\",\"says\":\"Nights to come\",\"need\":[\"%s\"],"
    "\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"head\",\"list\"]},"
    "{\"id\":\"head\",\"component\":\"Text\",\"text\":\"%s as a list\"},"
    "{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}}]}";

bool page_screens_call(const char *arguments) {
    return keys_kit_call("caller01", "screens", arguments);
}

bool page_screens_change(const char *kind, const char *name, const char *document, uint32_t made_from) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments,
                           "\"action\":\"try\",\"kind\":\"%s\",\"name\":\"%s\",\"reason\":\"A test\",\"made_from\":%u,\"document\":%s", kind, name,
                           (unsigned)made_from, document);
    return written > 0 && (size_t)written < sizeof arguments && page_screens_call(arguments);
}

bool page_screens_try(const char *kind, const char *name, const char *document) {
    return page_screens_change(kind, name, document, 0);
}

bool page_screens_try_nights(const char *name, const char *title, const char *need) {
    static char document[SCREENS_ARGUMENT_BYTES / 2];
    int written = snprintf(document, sizeof document, screens_nights_form, name, title, need, title);
    return written > 0 && (size_t)written < sizeof document && page_screens_try("block", name, document);
}

static bool screens_keep_over(uint32_t number, uint32_t stands) {
    static char arguments[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"keep\",\"number\":%u,\"confirm\":true,\"seen\":%u", (unsigned)number, (unsigned)stands);
    return written > 0 && (size_t)written < sizeof arguments && page_screens_call(arguments);
}

bool page_screens_keep(uint32_t number) {
    return screens_keep_over(number, 0);
}

bool page_screens_start(void) {
    return page_kit_start("PAGE_BLOCKS=on\nPAGE_PRESS=screens\n") && page_kit_club();
}

bool page_screens_shows(const char *address, const char *token, const char *words) {
    static char target[SCREENS_ARGUMENT_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=1280&line=80", address);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200 && page_kit_says(words);
}

void page_screens_all(ctest_t *test, const page_screens_look_case *looks, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, page_screens_shows(looks[index].address, looks[index].token, looks[index].shown) ? "" : looks[index].shown, "");
        CHECK_EQ_STR(test, page_kit_says(looks[index].hidden) ? looks[index].hidden : "", "");
    }
}

bool page_screens_kept_nights(const char *blocks, uint32_t number, uint32_t made_from) {
    static char page[SCREENS_ARGUMENT_BYTES / 2];
    int written = snprintf(page, sizeof page,
                           "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"says\":\"The month and every night\","
                           "\"need\":[\"basic\"],\"menu\":{\"place\":2,\"icon\":\"calendarToday\"},\"blocks\":[%s]}",
                           blocks);
    return written > 0 && (size_t)written < sizeof page && page_screens_change("page", "nights", page, made_from) && screens_keep_over(number, made_from);
}

bool page_screens_spoil(uint8_t kind, const char *name, const char *word) {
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
