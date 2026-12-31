#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/drv/pageserve/pageserve.h"

enum { ROOM_LINES = 32768, ROOM_DOCUMENT_BYTES = 2048, ROOM_TITLE_BYTES = 32, ROOM_FILLS = 256, ROOM_AFTER = 8, ROOM_STEPS = 512, ROOM_PLACE = 7,
       ROOM_READER = 2, ROOM_LOOKS = 20, ROOM_REST_MS = 61000 };

static const char room_form[] =
    "{\"name\":\"earlier_nights\",\"title\":\"%s\",\"says\":\"Nights to come\",\"need\":[\"basic\"],"
    "\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"head\",\"list\"]},"
    "{\"id\":\"head\",\"component\":\"Text\",\"text\":\"%s\"},"
    "{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}}],"
    "\"narrow\":[{\"id\":\"line\",\"component\":\"Text\",\"text\":\"%s\"}]}";

static char room_lines[ROOM_LINES];
static char room_alone[ROOM_LINES];
static core_buf_t room_out;

static const pageserve_asks *room_asks(void) {
    return &clubd_blocks_page.asks;
}

static bool room_begin(void) {
    const pageserve_ask ask = {.address = core_str_from_cstr("/nights"), .email = core_str_from_cstr("caller02@example.org"),
                               .person = {.number = ROOM_READER, .standing = PAGESERVE_KNOWN}, .wide = 412, .line = 38,
                               .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(room_lines, 0, sizeof room_lines);
    room_asks()->ops->turn_to(room_asks()->context, ROOM_PLACE);
    return core_buf_init(&room_out, room_lines, sizeof room_lines - 1u) && room_asks()->ops->begin(room_asks()->context, &ask);
}

static pageserve_step room_steps(uint32_t most) {
    pageserve_step step = PAGESERVE_MORE;
    room_asks()->ops->turn_to(room_asks()->context, ROOM_PLACE);
    for (uint32_t count = 0; count < most && step == PAGESERVE_MORE; count++) step = room_asks()->ops->step(room_asks()->context, &room_out);
    return step;
}

static bool room_fill(uint32_t number) {
    static char document[ROOM_DOCUMENT_BYTES];
    static char title[ROOM_TITLE_BYTES];
    static char target[ROOM_DOCUMENT_BYTES];
    (void)snprintf(title, sizeof title, "Filling number %u", (unsigned)number);
    int written = snprintf(document, sizeof document, room_form, title, title, title);
    if (written <= 0 || (size_t)written >= sizeof document || !page_screens_change("block", "earlier_nights", document, 1)) return false;
    (void)snprintf(target, sizeof target, "/look?at=/nights?try=%u&wide=412&line=38", (unsigned)number);
    clubd_kit_sim.client_count = 0;
    if (number % ROOM_LOOKS == 0 && hostsim_run_for(&clubd_kit_sim, ROOM_REST_MS) != HOSTSIM_RUNNING) return false;
    return page_kit_get(target, "page01") == 200 && page_kit_says(title);
}

static bool room_drawn_alone(void) {
    if (!page_screens_start() || !page_screens_try_nights("earlier_nights", "Three nights", "basic") || !page_screens_keep(1)) return false;
    if (!room_begin() || room_steps(ROOM_STEPS) != PAGESERVE_DONE) return false;
    memcpy(room_alone, room_lines, sizeof room_alone);
    return strstr(room_alone, "Three nights as a list") != NULL;
}

static bool room_filled(void) {
    uint32_t number = 2;
    uint32_t after = 0;
    while (number < ROOM_FILLS && !clubd_blocks_shelf_full() && room_fill(number)) number++;
    while (clubd_blocks_shelf_full() && after < ROOM_AFTER && room_fill(number + after)) after++;
    return after == ROOM_AFTER;
}

static void t_an_open_look_keeps_its_documents_when_others_fill_the_shelf(ctest_t *test) {
    CHECK(test, room_drawn_alone());
    CHECK(test, room_begin() && room_steps(1) == PAGESERVE_MORE);
    CHECK(test, room_filled());
    CHECK_EQ_U64(test, room_steps(ROOM_STEPS), PAGESERVE_DONE);
    CHECK_EQ_STR(test, room_lines, room_alone);
}

CTEST_SUITE("page_screens_room",
            {"an_open_look_keeps_its_documents_when_others_fill_the_shelf", t_an_open_look_keeps_its_documents_when_others_fill_the_shelf})
