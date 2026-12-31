#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/pageserve/pageserve.h"

enum { TRY_OWNER = 1, TRY_OTHER = 2, TRY_STEPS = 512, TRY_LAST_RUN = 0xa5, TRY_PROBLEM_BYTES = 192 };

static const char TRY_BLOCKS[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens\n";
static const char TRY_FIRST[] = "PAGE_PRESS=screens\n";
static const char TRY_WORDS[] = "Working times";
static const char TRY_SHIFTS[] = "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"says\":\"Every hour of yours\","
                                 "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"help\"},\"blocks\":[{\"block\":\"my_shifts\"}]}";
static const char *const TRY_ADDRESSES[] = {"/shifts?try=1", "/nights?try=1", "/?try=1", "/menu?try=1"};

typedef struct try_seat {
    core_buf_t out;
    pageserve_step step;
    char lines[PAGE_KIT_REPLY_BYTES];
} try_seat;

static clubd_page_room try_room;
static root_club_page try_first;
static root_club_page try_blocks;
static root_config try_root;
static try_seat try_seats[TRY_OTHER + 1];
static char try_alone[PAGE_KIT_REPLY_BYTES];

static const root_config *try_seated(void) {
    memset(&try_room, TRY_LAST_RUN, sizeof try_room);
    try_blocks = clubd_room_blocks_page;
    try_blocks.asks.context = &try_room;
    try_blocks.presses.context = &try_room;
    try_blocks.room_given = sizeof try_room;
    try_first = clubd_room_page;
    try_first.asks.context = &try_room;
    try_first.room_given = sizeof try_room;
    try_first.switched = &try_blocks;
    try_root = clubd_root_config;
    try_root.club_page = &try_first;
    return &try_root;
}

static bool try_start(const root_config *root, const char *lines) {
    return page_kit_start_root(root, lines) && page_kit_club() && page_screens_try("page", "shifts", TRY_SHIFTS);
}

static bool try_begin(const pageserve_asks *asks, uint32_t person, const char *address) {
    try_seat *seat = &try_seats[person];
    const char *email = person == TRY_OWNER ? "caller01@example.org" : "caller02@example.org";
    const pageserve_ask ask = {.address = core_str_from_cstr(address), .email = core_str_from_cstr(email),
                               .person = {.number = person, .standing = PAGESERVE_KNOWN}, .wide = 1280, .line = 80,
                               .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(seat->lines, 0, sizeof seat->lines);
    seat->step = PAGESERVE_MORE;
    if (asks->ops->turn_to != NULL) asks->ops->turn_to(asks->context, person);
    return core_buf_init(&seat->out, seat->lines, sizeof seat->lines - 1u) && asks->ops->begin(asks->context, &ask);
}

static void try_step(const pageserve_asks *asks, uint32_t person) {
    try_seat *seat = &try_seats[person];
    if (seat->step != PAGESERVE_MORE) return;
    if (asks->ops->turn_to != NULL) asks->ops->turn_to(asks->context, person);
    seat->step = asks->ops->step(asks->context, &seat->out);
}

static bool try_whole(const pageserve_asks *asks, uint32_t person, const char *address) {
    if (!try_begin(asks, person, address)) return false;
    for (uint32_t count = 0; count < TRY_STEPS; count++) try_step(asks, person);
    if (try_seats[person].step != PAGESERVE_DONE) asks->ops->drop(asks->context);
    return try_seats[person].step == PAGESERVE_DONE;
}

static bool try_other_sees_nothing(const pageserve_asks *asks, const char *address) {
    return try_whole(asks, TRY_OTHER, address) && strstr(try_seats[TRY_OTHER].lines, TRY_WORDS) == NULL;
}

static bool try_both_in_turn(const pageserve_asks *asks, const char *address) {
    if (!try_begin(asks, TRY_OWNER, address) || !try_begin(asks, TRY_OTHER, address)) return false;
    for (uint32_t count = 0; count < TRY_STEPS * 2; count++) try_step(asks, TRY_OWNER + count % 2);
    return try_seats[TRY_OWNER].step == PAGESERVE_DONE && try_seats[TRY_OTHER].step == PAGESERVE_DONE;
}

static void try_check_blocks(ctest_t *test, const root_config *root) {
    const pageserve_asks *asks = &root->club_page->switched->asks;
    CHECK(test, try_start(root, TRY_BLOCKS));
    for (size_t index = 0; index < sizeof TRY_ADDRESSES / sizeof TRY_ADDRESSES[0]; index++) {
        CHECK_EQ_STR(test, try_other_sees_nothing(asks, TRY_ADDRESSES[index]) ? "" : TRY_ADDRESSES[index], "");
        memcpy(try_alone, try_seats[TRY_OTHER].lines, sizeof try_alone);
        CHECK_EQ_STR(test, try_both_in_turn(asks, TRY_ADDRESSES[index]) ? "" : TRY_ADDRESSES[index], "");
        CHECK(test, strstr(try_seats[TRY_OWNER].lines, TRY_WORDS) != NULL);
        CHECK_EQ_STR(test, try_seats[TRY_OTHER].lines, try_alone);
    }
}

static void t_a_try_is_seen_by_its_person_alone_on_the_linked_pages(ctest_t *test) {
    try_check_blocks(test, &clubd_root_config);
}

static void t_a_try_is_seen_by_its_person_alone_on_the_pages_in_a_room(ctest_t *test) {
    try_check_blocks(test, try_seated());
}

static void try_check_first(ctest_t *test, const root_config *root) {
    const pageserve_asks *asks = &root->club_page->asks;
    CHECK(test, try_start(root, TRY_FIRST));
    CHECK(test, !try_begin(asks, TRY_OWNER, "/?try=1") && !try_begin(asks, TRY_OTHER, "/?try=1"));
    CHECK(test, try_other_sees_nothing(asks, "/"));
    memcpy(try_alone, try_seats[TRY_OTHER].lines, sizeof try_alone);
    CHECK(test, try_whole(asks, TRY_OWNER, "/") && strstr(try_seats[TRY_OWNER].lines, TRY_WORDS) == NULL);
    CHECK(test, try_other_sees_nothing(asks, "/"));
    CHECK_EQ_STR(test, try_seats[TRY_OTHER].lines, try_alone);
}

static void t_the_first_page_alone_knows_no_try(ctest_t *test) {
    try_check_first(test, &clubd_root_config);
    try_check_first(test, try_seated());
}

static void t_a_page_that_is_off_stays_off_in_a_try(ctest_t *test) {
    static const char off[] = "There is no such page for you.";
    char problem[TRY_PROBLEM_BYTES] = {0};
    const root_config *root = try_seated();
    CHECK(test, try_start(root, "PAGE_BLOCKS=on\nPAGE_PRESS=screens\nPAGE_OFF=/shifts\n"));
    CHECK(test, try_whole(&try_blocks.asks, TRY_OWNER, TRY_ADDRESSES[0]) && strstr(try_seats[TRY_OWNER].lines, off) != NULL);
    CHECK(test, clubd_page_room_check(&try_room, problem, sizeof problem));
    CHECK(test, try_whole(&try_blocks.asks, TRY_OWNER, TRY_ADDRESSES[0]) && strstr(try_seats[TRY_OWNER].lines, off) != NULL);
}

CTEST_SUITE("clubd_page_try_room",
            {"a_try_is_seen_by_its_person_alone_on_the_linked_pages", t_a_try_is_seen_by_its_person_alone_on_the_linked_pages},
            {"a_try_is_seen_by_its_person_alone_on_the_pages_in_a_room", t_a_try_is_seen_by_its_person_alone_on_the_pages_in_a_room},
            {"the_first_page_alone_knows_no_try", t_the_first_page_alone_knows_no_try},
            {"a_page_that_is_off_stays_off_in_a_try", t_a_page_that_is_off_stays_off_in_a_try})
