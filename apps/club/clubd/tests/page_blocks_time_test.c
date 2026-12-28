#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/clubd_page_compose.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/pageserve/pageserve.h"

enum { TIME_STEPS = 256, TIME_SYNC_MS = 30000, TIME_BAR_PERSON = 2 };

typedef struct time_edge {
    int64_t now_utc;
    const char *title;
    const char *night;
} time_edge;

static const time_edge TIME_EDGES[] = {
    {1800075540, "\"when\":\"The event of tonight is over. Next: Saturday 16 January", "As of 06:59"},
    {1800075600, "\"title\":\"Velvet Saturday\"", "As of 07:00"},
    {1806206340, "\"when\":\"No event tonight.", "As of 06:59"},
    {1806206400, "\"when\":\"No event tonight.", "As of 07:00"},
    {1824958740, "\"when\":\"No event tonight.", "As of 06:59"},
    {1824958800, "\"when\":\"No event tonight.", "As of 07:00"},
};

static char time_lines[PAGE_KIT_REPLY_BYTES];
static club_page_size time_size;

static bool time_club(void) {
    return page_kit_start("PAGE_BLOCKS=on\nPAGE_LINKS=site=https://www.example.org\nPAGE_NOTE=Practice run\n") && page_kit_club();
}

static bool time_composed(const char *address, const char *email, int64_t now_utc) {
    club_page_wish wish = {.address = core_str_from_cstr(address), .email = core_str_from_cstr(email), .now_utc = now_utc, .wide = 412, .line = 38};
    core_buf_t lines;
    memset(time_lines, 0, sizeof time_lines);
    if (!core_buf_init(&lines, time_lines, sizeof time_lines - 1u)) return false;
    return club_page_compose(&clubd_kit_sim.memory, &wish, &lines, &time_size);
}

static bool time_says(const char *words) {
    return strstr(time_lines, words) != NULL;
}

static void t_the_day_of_the_club_changes_at_seven_also_when_the_clock_does(ctest_t *test) {
    CHECK(test, time_club());
    for (size_t index = 0; index < sizeof TIME_EDGES / sizeof TIME_EDGES[0]; index++) {
        CHECK(test, time_composed("/", "caller02@example.org", TIME_EDGES[index].now_utc));
        CHECK_EQ_STR(test, time_says(TIME_EDGES[index].title) ? "" : time_lines, "");
        CHECK_EQ_STR(test, time_says(TIME_EDGES[index].night) ? "" : time_lines, "");
    }
    CHECK(test, time_composed("/", "caller02@example.org", TIME_EDGES[0].now_utc) && !time_says("\"day_words\":\"Tonight, Sat 16 Jan"));
    CHECK(test, time_composed("/", "caller02@example.org", TIME_EDGES[1].now_utc) && time_says("Velvet Saturday"));
}

static void t_a_page_made_without_a_socket_has_the_same_bytes(ctest_t *test) {
    static const struct { const char *address; const char *target; const char *email; const char *token; } looks[] = {
        {"/", "/look?at=/&wide=412&line=38", "caller02@example.org", "page02"},
        {"/nights", "/look?at=/nights&wide=412&line=38", "caller01@example.org", "page01"},
        {"/night/2027-01-16", "/look?at=/night/2027-01-16&wide=412&line=38", "caller03@example.org", "page03"},
        {"/shifts", "/look?at=/shifts&wide=412&line=38", "caller02@example.org", "page02"},
        {"/menu", "/look?at=/menu&wide=412&line=38", "caller04@example.org", "page04"},
        {"/cases/12", "/look?at=/cases/12&wide=412&line=38", "caller04@example.org", "page04"},
        {"/", "/look?at=/&wide=412&line=38", "caller06@example.org", "page06"}};
    CHECK(test, time_club());
    for (size_t index = 0; index < sizeof looks / sizeof looks[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(looks[index].target, looks[index].token), 200);
        CHECK(test, time_composed(looks[index].address, looks[index].email, hostsim_wall_ms(&clubd_kit_sim) / 1000));
        CHECK_EQ_STR(test, time_lines, page_kit_reply);
        CHECK_EQ_U64(test, time_size.bytes, strlen(page_kit_reply));
    }
}

static void t_the_size_of_a_page_is_told(ctest_t *test) {
    CHECK(test, time_club());
    CHECK(test, time_composed("/", "caller02@example.org", hostsim_wall_ms(&clubd_kit_sim) / 1000));
    CHECK(test, time_size.parts > 20 && time_size.bytes > 1000);
    CHECK_EQ_U64(test, time_size.reads, 5);
    CHECK(test, time_size.slowest.len > 0);
    CHECK(test, time_composed("/menu", "caller02@example.org", hostsim_wall_ms(&clubd_kit_sim) / 1000));
    CHECK_EQ_U64(test, time_size.reads, 0);
}

static const pageserve_asks *time_asks(void) {
    return &clubd_blocks_page.asks;
}

static bool time_begun(const char *address) {
    pageserve_ask ask = {.address = core_str_from_cstr(address), .email = core_str_from_cstr("caller02@example.org"),
                         .person = {.number = TIME_BAR_PERSON, .standing = PAGESERVE_KNOWN}, .wide = 412, .line = 38,
                         .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    time_asks()->turn_to(time_asks()->context, 0);
    return time_asks()->begin(time_asks()->context, &ask);
}

static pageserve_step time_stepped(uint32_t steps) {
    core_buf_t lines;
    pageserve_step step = PAGESERVE_MORE;
    memset(time_lines, 0, sizeof time_lines);
    if (!core_buf_init(&lines, time_lines, sizeof time_lines - 1u)) return PAGESERVE_FAILED;
    time_asks()->turn_to(time_asks()->context, 0);
    for (uint32_t count = 0; count < steps && step == PAGESERVE_MORE; count++) step = time_asks()->step(time_asks()->context, &lines);
    return step;
}

static bool time_removed(void) {
    keys_kit_sent.events = 2;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, TIME_SYNC_MS) == HOSTSIM_RUNNING;
}

static void time_check_gone(ctest_t *test) {
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Velvet Saturday") && !page_kit_says("Slow Music"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/night/2027-01-17&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("No event on this night.") && !page_kit_says("Slow Music"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/shifts&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Masks and Mirrors") && !page_kit_says("Slow Music") && !page_kit_says("could not be read"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights?after=b4.e1000000-0000-0000-0000-000000000003&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Velvet Saturday"));
}

static void t_an_event_removed_before_or_after_a_look_is_gone(ctest_t *test) {
    CHECK(test, time_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/night/2027-01-17&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Slow Music"));
    CHECK(test, time_removed());
    time_check_gone(test);
}

static void t_an_event_removed_during_a_look_is_not_on_the_page(ctest_t *test) {
    static const char *const addresses[] = {"/nights", "/night/2027-01-17", "/shifts", "/"};
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        for (uint32_t steps = 1; steps < 4; steps++) {
            CHECK(test, time_club() && time_begun(addresses[index]));
            CHECK_EQ_U64(test, time_stepped(steps), PAGESERVE_MORE);
            CHECK(test, time_removed());
            CHECK_EQ_U64(test, time_stepped(TIME_STEPS), PAGESERVE_DONE);
            CHECK_EQ_STR(test, time_says("Slow Music") ? time_lines : "", "");
        }
    }
}

static void t_a_person_removed_during_a_look_gets_no_page(ctest_t *test) {
    CHECK(test, time_club() && time_begun("/shifts"));
    CHECK_EQ_U64(test, time_stepped(1), PAGESERVE_MORE);
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK_EQ_U64(test, time_stepped(TIME_STEPS), PAGESERVE_FAILED);
    CHECK_EQ_STR(test, time_lines, "");
}

static void t_no_page_is_made_without_a_socket_while_a_look_runs(ctest_t *test) {
    static char alone[PAGE_KIT_REPLY_BYTES];
    CHECK(test, time_club() && time_begun("/shifts"));
    CHECK_EQ_U64(test, time_stepped(TIME_STEPS), PAGESERVE_DONE);
    memcpy(alone, time_lines, sizeof alone);
    CHECK(test, time_begun("/shifts") && !clubd_blocks_free());
    CHECK(test, !time_composed("/", "caller01@example.org", hostsim_wall_ms(&clubd_kit_sim) / 1000));
    CHECK_EQ_STR(test, time_lines, "");
    CHECK_EQ_U64(test, time_size.bytes + time_size.reads, 0);
    CHECK_EQ_U64(test, time_stepped(TIME_STEPS), PAGESERVE_DONE);
    CHECK_EQ_STR(test, time_lines, alone);
    CHECK(test, clubd_blocks_free() && time_composed("/", "caller01@example.org", hostsim_wall_ms(&clubd_kit_sim) / 1000));
}

CTEST_SUITE("clubd_page_blocks_time",
            {"the_day_of_the_club_changes_at_seven_also_when_the_clock_does", t_the_day_of_the_club_changes_at_seven_also_when_the_clock_does},
            {"a_page_made_without_a_socket_has_the_same_bytes", t_a_page_made_without_a_socket_has_the_same_bytes},
            {"the_size_of_a_page_is_told", t_the_size_of_a_page_is_told},
            {"no_page_is_made_without_a_socket_while_a_look_runs", t_no_page_is_made_without_a_socket_while_a_look_runs},
            {"an_event_removed_before_or_after_a_look_is_gone", t_an_event_removed_before_or_after_a_look_is_gone},
            {"an_event_removed_during_a_look_is_not_on_the_page", t_an_event_removed_during_a_look_is_not_on_the_page},
            {"a_person_removed_during_a_look_gets_no_page", t_a_person_removed_during_a_look_gets_no_page})
