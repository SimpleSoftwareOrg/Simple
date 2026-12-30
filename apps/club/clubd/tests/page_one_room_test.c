#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { ONE_LOOKS = 9, ONE_REPLIES = ONE_LOOKS + 1, ONE_TEXT_BYTES = 8192, ONE_SAID_BYTES = 192, ONE_LAST_RUN = 0xa5, ONE_GAP_MS = 5200, ONE_BEHIND = 64 };

typedef struct one_look {
    const char *target;
    const char *token;
} one_look;

typedef struct one_run {
    uint16_t status[ONE_REPLIES];
    uint8_t shown[ONE_REPLIES][SHA256_BYTES];
    page_kit_record record;
} one_run;

_Static_assert(ONE_SAID_BYTES < PAGE_KIT_REPLY_BYTES, "what a press says is copied from the reply");

static const one_look ONE_ASKED[ONE_LOOKS] = {{"/look?at=/&wide=412&line=38", "page01"},           {"/look?at=/&wide=1280&line=90", "page02"},
                                              {"/look?at=/shifts&wide=412&line=38", "page02"},     {"/look?at=/nights&wide=412&line=38", "page01"},
                                              {"/look?at=/menu&wide=412&line=38", "page02"},       {"/look?at=/knowhow&wide=412&line=38", "page01"},
                                              {"/look?at=/money&wide=412&line=38", "page01"},      {"/look?at=/nowhere&wide=412&line=38", "page01"},
                                              {"/look?at=/night/2027-01-16&wide=412&line=38", "page03"}};
static const char ONE_BLOCKS[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n";
static const char ONE_CREATED[] = "Created article ";

static clubd_page_room one_room;
static _Alignas(_Alignof(clubd_page_room)) unsigned char one_wide[sizeof(clubd_page_room) + ONE_BEHIND];
static root_club_page one_first;
static root_club_page one_blocks;
static root_config one_root;
static char one_text[ONE_TEXT_BYTES];
static char one_said[ONE_SAID_BYTES];
static char one_body[ONE_SAID_BYTES];

static const root_config *one_seated(void) {
    one_blocks = clubd_room_blocks_page;
    one_blocks.asks.context = &one_room;
    one_blocks.room_given = sizeof one_room;
    one_blocks.presses.context = &one_room;
    one_first = clubd_room_page;
    one_first.asks.context = &one_room;
    one_first.room_given = sizeof one_room;
    one_first.switched = &one_blocks;
    one_root = clubd_root_config;
    one_root.club_page = &one_first;
    return &one_root;
}

static bool one_article(void) {
    const char *said = strstr(keys_kit_reply, ONE_CREATED);
    unsigned long number = said == NULL ? 0 : strtoul(said + strlen(ONE_CREATED), NULL, 10);
    int written = snprintf(one_body, sizeof one_body,
                           "{\"tap\":\"knowhow.read\",\"thing\":\"%lu\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", number);
    return number != 0 && written > 0 && (size_t)written < sizeof one_body;
}

static uint16_t one_press(void) {
    core_buf_t text;
    if (!core_buf_init(&text, one_text, sizeof one_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(one_body));
    core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token("page02"));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(one_body));
    if (core_buf_overflow(&text)) return 0;
    clubd_kit_sim.client_count = 0;
    uint32_t client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), one_text, core_buf_len(&text) & UINT32_MAX);
    return hostsim_client_pages(&clubd_kit_sim, client) && page_kit_wait() ? page_kit_status(client) : 0;
}

static bool one_keep(one_run *run, size_t place, uint16_t status) {
    run->status[place] = status;
    if (status == 0 || hostsim_run_for(&clubd_kit_sim, ONE_GAP_MS) != HOSTSIM_RUNNING) return false;
    return sha256_of(page_kit_reply, strlen(page_kit_reply), run->shown[place]);
}

static bool one_ran(const root_config *root, const char *lines, one_run *run) {
    memset(run, 0, sizeof *run);
    if (!page_kit_start_root(root, lines) || !page_kit_club()) return false;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Count the till.\"")) return false;
    if (!one_article()) return false;
    for (size_t place = 0; place < ONE_LOOKS; place++) {
        if (!one_keep(run, place, page_kit_get(ONE_ASKED[place].target, ONE_ASKED[place].token))) return false;
    }
    if (!one_keep(run, ONE_LOOKS, one_press())) return false;
    memcpy(one_said, page_kit_reply, sizeof one_said - 1);
    return page_kit_stop(&run->record);
}

static void one_check_same(ctest_t *test, const one_run *linked, const one_run *roomed) {
    for (size_t place = 0; place < ONE_REPLIES; place++) CHECK_EQ_U64(test, roomed->status[place], linked->status[place]);
    CHECK_EQ_MEM(test, roomed->shown, sizeof roomed->shown, linked->shown, sizeof linked->shown);
    CHECK_EQ_MEM(test, &roomed->record, sizeof roomed->record, &linked->record, sizeof linked->record);
}

static void t_the_pages_in_one_room_answer_as_the_linked_ones(ctest_t *test) {
    static one_run linked;
    static one_run roomed;
    CHECK(test, one_ran(&clubd_root_config, ONE_BLOCKS, &linked));
    CHECK_EQ_U64(test, linked.status[0], 200);
    CHECK_EQ_U64(test, linked.status[ONE_LOOKS], 200);
    CHECK_EQ_STR(test, one_said, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    memset(&one_room, ONE_LAST_RUN, sizeof one_room);
    CHECK(test, one_ran(one_seated(), ONE_BLOCKS, &roomed));
    one_check_same(test, &linked, &roomed);
    CHECK(test, one_ran(one_seated(), ONE_BLOCKS, &roomed));
    one_check_same(test, &linked, &roomed);
}

static void t_the_first_page_in_one_room_answers_as_the_linked_one(ctest_t *test) {
    static one_run linked;
    static one_run roomed;
    CHECK(test, one_ran(&clubd_root_config, "", &linked));
    CHECK_EQ_U64(test, linked.status[0], 200);
    memset(&one_room, ONE_LAST_RUN, sizeof one_room);
    CHECK(test, one_ran(one_seated(), "", &roomed));
    one_check_same(test, &linked, &roomed);
}

static void t_a_new_start_keeps_no_page_of_the_last_file(ctest_t *test) {
    CHECK(test, page_kit_start_root(one_seated(), ONE_BLOCKS) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/money&wide=412&line=38", "page01"), 200);
    CHECK(test, one_room.blocks.kept.look != NULL && one_room.blocks.reads > 0);
    one_blocks.told(&one_room, &(root_page_facts){.ports = &clubd_kit_sim.memory.pages.ports, .room_bytes = sizeof one_room});
    CHECK(test, one_room.blocks.kept.look == NULL && one_room.blocks.reads == 0);
    CHECK(test, one_blocks.owned(&one_room) && !clubd_page_room_under_way(&one_room));
}

static void t_the_room_has_the_rules_of_the_linked_pages(ctest_t *test) {
    const pageblocks_rules linked = clubd_plan_rules;
    CHECK(test, page_kit_start_root(one_seated(), ONE_BLOCKS));
    CHECK(test, one_room.rules.address_count > 0);
    CHECK(test, one_room.rules.documents == linked.documents && one_room.rules.needs == linked.needs);
    CHECK(test, one_room.rules.classes == linked.classes && one_room.rules.class_words == linked.class_words);
    CHECK(test, one_room.rules.letters == linked.letters && one_room.rules.drawn == linked.drawn);
    CHECK_EQ_I64(test, one_room.rules.base_offset_s, linked.base_offset_s);
    CHECK_EQ_U64(test, one_room.rules.viewer_classes, linked.viewer_classes);
}

static void t_the_check_needs_nothing_told(ctest_t *test) {
    char problem[ONE_SAID_BYTES] = {0};
    memset(&one_room, ONE_LAST_RUN, sizeof one_room);
    CHECK(test, clubd_page_room_check(&one_room, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "");
}

static void t_no_press_of_the_last_start_is_under_way(ctest_t *test) {
    const pageserve_press press = {.handle = {.ticket = 1, .person = 2}, .person = {.number = 2, .standing = PAGESERVE_KNOWN}};
    CHECK(test, page_kit_start_root(one_seated(), ONE_BLOCKS) && page_kit_club());
    CHECK(test, one_blocks.presses.begin(&one_room, &press));
    one_room.blocks.press.seats[0].closed = NULL;
    CHECK(test, clubd_page_room_under_way(&one_room));
    CHECK(test, page_kit_start_root(one_seated(), ""));
    CHECK(test, !clubd_page_room_under_way(&one_room));
    memset(&one_room, ONE_LAST_RUN, sizeof one_room);
    CHECK(test, page_kit_start_root(one_seated(), ""));
    CHECK(test, !clubd_page_room_under_way(&one_room));
}

static void one_check_off(ctest_t *test) {
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("There is no such page for you."));
}

static void t_a_page_that_is_off_stays_off_after_a_check(ctest_t *test) {
    char problem[ONE_SAID_BYTES] = {0};
    CHECK(test, page_kit_start_root(one_seated(), "PAGE_BLOCKS=on\nPAGE_OFF=/nights\n") && page_kit_club());
    one_check_off(test);
    CHECK(test, clubd_page_room_check(&one_room, problem, sizeof problem));
    one_check_off(test);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/menu&wide=412&line=38", "page02"), 200);
    CHECK(test, !page_kit_says("There is no such page for you."));
}

static bool one_untouched(size_t from, size_t until) {
    size_t place = from;
    while (place < until && one_wide[place] == ONE_LAST_RUN) place++;
    return place == until;
}

static bool one_wide_started(size_t shift, size_t given, const char *lines) {
    const root_config *root = one_seated();
    one_first.asks.context = one_wide + shift;
    one_first.room_given = given;
    one_blocks.asks.context = one_wide + shift;
    one_blocks.presses.context = one_wide + shift;
    one_blocks.room_given = given;
    memset(one_wide, ONE_LAST_RUN, sizeof one_wide);
    return page_kit_start_root(root, lines);
}

static void one_check_unfit(ctest_t *test, size_t shift, size_t given) {
    static const char *const starts[] = {"", "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n"};
    for (size_t index = 0; index < sizeof starts / sizeof starts[0]; index++) {
        CHECK(test, one_wide_started(shift, given, starts[index]));
        CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "no page server: its room is missing, too small or not aligned"), 1);
        CHECK(test, one_untouched(0, sizeof one_wide));
    }
}

static void t_a_room_that_does_not_fit_is_said_and_no_byte_is_written(ctest_t *test) {
    one_check_unfit(test, 0, sizeof(clubd_page_room) - 1U);
    one_check_unfit(test, 1, sizeof(clubd_page_room));
}

static void t_a_room_that_fits_is_written_and_nothing_behind_it(ctest_t *test) {
    CHECK(test, one_wide_started(0, sizeof(clubd_page_room), ONE_BLOCKS) && page_kit_club());
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "no page server: its room is missing, too small or not aligned"), 0);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=412&line=38", "page01"), 200);
    CHECK(test, !one_untouched(0, sizeof(clubd_page_room)));
    CHECK(test, one_untouched(sizeof(clubd_page_room), sizeof one_wide));
}

static void t_a_page_that_nobody_gave_a_room_is_said(ctest_t *test) {
    char problem[ONE_SAID_BYTES] = {0};
    const root_config *root = one_seated();
    one_first.asks.context = NULL;
    CHECK(test, page_kit_start_root(root, ""));
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "no page server: its room is missing, too small or not aligned"), 1);
    root = one_seated();
    one_blocks.presses.context = NULL;
    CHECK(test, page_kit_start_root(root, ONE_BLOCKS));
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "no page server: its room is missing, too small or not aligned"), 1);
    CHECK(test, !clubd_page_room_check(NULL, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the pages have no room");
}

static void t_told_itself_refuses_a_room_that_does_not_fit(ctest_t *test) {
    const root_page_facts small = {.ports = &clubd_kit_sim.memory.pages.ports, .room_bytes = sizeof one_room - 1U};
    memset(one_wide, ONE_LAST_RUN, sizeof one_wide);
    clubd_room_page.told(one_wide, &small);
    clubd_room_blocks_page.told(one_wide, &small);
    clubd_room_page.told(NULL, &small);
    clubd_room_blocks_page.told(one_wide + 1, &(root_page_facts){.room_bytes = sizeof one_room});
    CHECK(test, one_untouched(0, sizeof one_wide));
}

CTEST_SUITE("clubd_page_one_room", {"the_pages_in_one_room_answer_as_the_linked_ones", t_the_pages_in_one_room_answer_as_the_linked_ones},
            {"the_first_page_in_one_room_answers_as_the_linked_one", t_the_first_page_in_one_room_answers_as_the_linked_one},
            {"a_new_start_keeps_no_page_of_the_last_file", t_a_new_start_keeps_no_page_of_the_last_file},
            {"the_room_has_the_rules_of_the_linked_pages", t_the_room_has_the_rules_of_the_linked_pages},
            {"the_check_needs_nothing_told", t_the_check_needs_nothing_told},
            {"no_press_of_the_last_start_is_under_way", t_no_press_of_the_last_start_is_under_way},
            {"a_page_that_is_off_stays_off_after_a_check", t_a_page_that_is_off_stays_off_after_a_check},
            {"a_room_that_does_not_fit_is_said_and_no_byte_is_written", t_a_room_that_does_not_fit_is_said_and_no_byte_is_written},
            {"a_room_that_fits_is_written_and_nothing_behind_it", t_a_room_that_fits_is_written_and_nothing_behind_it},
            {"a_page_that_nobody_gave_a_room_is_said", t_a_page_that_nobody_gave_a_room_is_said},
            {"told_itself_refuses_a_room_that_does_not_fit", t_told_itself_refuses_a_room_that_does_not_fit})
