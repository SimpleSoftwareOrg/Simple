#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { SAME_TARGETS = 7, SAME_TOKENS = 5, SAME_AT_ONCE = 8, SAME_LOOKS = 10 };

static const char SAME_VIEWER[] = "PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\nPAGE_NOTE=Practice run\n"
                                  "PAGE_LINKS=keys=https://keys.example.org;site=https://www.example.org\n";
static const char *const SAME_WORDS[] = {"", "PAGE_BLOCKS=off\n", "PAGE_BLOCKS=yes\n"};
static const char *const same_targets[SAME_TARGETS] = {
    "/look?at=/&wide=412&line=38", "/look?at=/&wide=359&line=30", "/look?at=/nights&wide=412&line=38", "/look?at=/night/2027-01-16&wide=412&line=38",
    "/look?at=/menu&wide=1200&line=38", "/look?at=/?after=nights.e1000000-0000-0000-0000-000000000003&wide=412&line=38", "/"};
static const char *const same_tokens[SAME_TOKENS] = {"page01", "page02", "page04", "page05", "page06"};

static char same_kept[SAME_TARGETS * SAME_TOKENS][PAGE_KIT_REPLY_BYTES];
static char same_setting[512];

static bool same_club(const char *more) {
    core_buf_t text;
    memset(same_setting, 0, sizeof same_setting);
    if (!core_buf_init(&text, same_setting, sizeof same_setting - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr(more));
    core_buf_put_str(&text, core_str_from_cstr(SAME_VIEWER));
    return page_kit_start(same_setting) && page_kit_club();
}

static void same_admit_viewer(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static uint16_t same_ask_once(const char *target, const char *token) {
    uint16_t status;
    uint32_t client;
    clubd_kit_sim.client_count = 0;
    client = page_kit_ask(target, token);
    if (client == 0 || !page_kit_wait()) return 0;
    status = page_kit_status(client);
    return hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait() ? status : 0;
}

static void same_people(ctest_t *test, bool keep) {
    for (size_t index = 0; index < SAME_TARGETS * SAME_TOKENS; index++) {
        CHECK_EQ_U64(test, same_ask_once(same_targets[index / SAME_TOKENS], same_tokens[index % SAME_TOKENS]), 200);
        if (keep) memcpy(same_kept[index], page_kit_reply, sizeof page_kit_reply);
        CHECK_EQ_STR(test, page_kit_reply, same_kept[index]);
    }
}

static void t_the_first_page_stays_the_same_while_the_setting_is_off(ctest_t *test) {
    for (size_t index = 0; index < sizeof SAME_WORDS / sizeof SAME_WORDS[0]; index++) {
        CHECK(test, same_club(SAME_WORDS[index]));
        CHECK_EQ_U64(test, kit_said("clubd: PAGE_BLOCKS is left out"), index == 2);
        CHECK(test, clubd_kit_sim.memory.pages.page == &clubd_app_page);
        same_people(test, index == 0);
        CHECK(test, strstr(same_kept[1], "\"surface\":\"page\"") != NULL && strstr(same_kept[1], "\"stamp\"") == NULL);
    }
}

static const char *const same_viewer_targets[] = {
    "/look?at=/&wide=412&line=38", "/look?at=/&wide=359&line=30", "/look?at=/?area=door&wide=412&line=38", "/look?at=/nights&wide=412&line=38",
    "/look?at=/night/2027-01-16&wide=412&line=38", "/look?at=/shifts&wide=412&line=38", "/look?at=/menu&wide=412&line=38",
    "/look?at=/&holds=page.1614d944992c3898.71.40.1004&wide=412&line=38"};
enum { SAME_VIEWER_TARGETS = sizeof same_viewer_targets / sizeof same_viewer_targets[0] };
static const char *const same_bar_targets[] = {"/look?at=/&wide=412&line=38", "/look?at=/bar&wide=412&line=38", "/look?at=/bar/group/10&wide=412&line=38",
                                               "/look?at=/bar/101&wide=412&line=38", "/look?at=/knowhow&wide=412&line=38",
                                               "/look?at=/knowhow/7&wide=412&line=38"};
enum { SAME_BAR_TARGETS = sizeof same_bar_targets / sizeof same_bar_targets[0] };

static void same_viewer(ctest_t *test, bool keep) {
    same_admit_viewer();
    for (size_t index = 0; index < SAME_VIEWER_TARGETS; index++) {
        CHECK_EQ_U64(test, same_ask_once(same_viewer_targets[index], "service_reader"), 200);
        if (keep) memcpy(same_kept[index], page_kit_reply, sizeof page_kit_reply);
        CHECK_EQ_STR(test, page_kit_reply, same_kept[index]);
    }
    CHECK_EQ_U64(test, same_ask_once("/look?at=/?area=pay&wide=412&line=38", "service_reader"), 503);
}

static void t_the_viewer_sees_the_same_with_the_new_pages_on(ctest_t *test) {
    CHECK(test, same_club(""));
    same_admit_viewer();
    for (size_t index = 0; index < SAME_VIEWER_TARGETS; index++) {
        CHECK_EQ_U64(test, same_ask_once(same_viewer_targets[index], "service_reader"), 200);
        memcpy(same_kept[index], page_kit_reply, sizeof page_kit_reply);
    }
    CHECK(test, same_club("PAGE_BLOCKS=on\n"));
    CHECK(test, clubd_kit_sim.memory.pages.page == &clubd_blocks_page);
    same_viewer(test, false);
}

static void t_the_viewer_sees_the_same_at_the_addresses_of_the_bar_and_the_know_how(ctest_t *test) {
    static const char *const lines[] = {"", "PAGE_BLOCKS=on\n"};
    for (size_t index = 0; index < SAME_BAR_TARGETS * 2; index++) {
        size_t place = index % SAME_BAR_TARGETS;
        if (place == 0) CHECK(test, same_club(lines[index / SAME_BAR_TARGETS]));
        same_admit_viewer();
        CHECK_EQ_U64(test, same_ask_once(same_bar_targets[place], "service_reader"), 200);
        if (index < SAME_BAR_TARGETS) memcpy(same_kept[place], page_kit_reply, sizeof page_kit_reply);
        CHECK_EQ_STR(test, page_kit_reply, same_kept[place]);
    }
}

static void same_all_at_once(ctest_t *test, const char *const *targets, const char *const *tokens) {
    uint32_t clients[SAME_AT_ONCE];
    for (size_t index = 0; index < SAME_AT_ONCE; index++) {
        CHECK_EQ_U64(test, same_ask_once(targets[index], tokens[index]), 200);
        memcpy(same_kept[index], page_kit_reply, sizeof page_kit_reply);
    }
    clubd_kit_sim.client_count = 0;
    for (size_t index = 0; index < SAME_AT_ONCE; index++) clients[index] = page_kit_ask(targets[index], tokens[index]);
    CHECK(test, page_kit_wait());
    for (size_t index = 0; index < SAME_AT_ONCE; index++) {
        CHECK_EQ_U64(test, page_kit_status(clients[index]), 200);
        CHECK_EQ_STR(test, page_kit_reply, same_kept[index]);
    }
}

static void t_eight_looks_at_once_are_not_mixed_up(ctest_t *test) {
    static const char *const targets[SAME_AT_ONCE] = {
        "/look?at=/&wide=412&line=38", "/look?at=/nights&wide=412&line=38", "/look?at=/shifts&wide=412&line=38", "/look?at=/shifts&wide=412&line=38",
        "/look?at=/menu&wide=412&line=38", "/look?at=/night/2027-01-16&wide=412&line=38", "/look?at=/&wide=412&line=38", "/look?at=/&wide=412&line=38"};
    static const char *const tokens[SAME_AT_ONCE] = {"page01", "page02", "page02", "page03", "page04", "page03", "page05", "page06"};
    CHECK(test, same_club("PAGE_BLOCKS=on\n"));
    same_all_at_once(test, targets, tokens);
}

static bool same_run(uint32_t looks, page_kit_record *record) {
    if (!same_club("PAGE_BLOCKS=on\n")) return false;
    for (uint32_t look = 0; look < SAME_LOOKS; look++) {
        clubd_kit_sim.client_count = 0;
        if (look < looks && page_kit_ask(same_targets[look % (SAME_TARGETS - 2u)], same_tokens[look % SAME_TOKENS]) == 0) return false;
        if (!page_kit_wait() || (look < looks && page_kit_status(1) != 200)) return false;
    }
    return page_kit_stop(record);
}

static void t_looks_leave_no_event_and_no_state(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, same_run(0, &without));
    CHECK(test, same_run(SAME_LOOKS, &with));
    CHECK(test, without.next_seq[0] > 1 && without.log_bytes > 0 && without.state_count > 20);
    CHECK_EQ_MEM(test, with.next_seq, sizeof with.next_seq, without.next_seq, sizeof without.next_seq);
    CHECK_EQ_MEM(test, with.log, sizeof with.log, without.log, sizeof without.log);
    CHECK_EQ_MEM(test, with.states, sizeof with.states, without.states, sizeof without.states);
}

CTEST_SUITE("clubd_page_blocks_same", {"the_first_page_stays_the_same_while_the_setting_is_off", t_the_first_page_stays_the_same_while_the_setting_is_off},
            {"the_viewer_sees_the_same_with_the_new_pages_on", t_the_viewer_sees_the_same_with_the_new_pages_on},
            {"the_viewer_sees_the_same_at_the_addresses_of_the_bar_and_the_know_how",
             t_the_viewer_sees_the_same_at_the_addresses_of_the_bar_and_the_know_how},
            {"eight_looks_at_once_are_not_mixed_up", t_eight_looks_at_once_are_not_mixed_up},
            {"looks_leave_no_event_and_no_state", t_looks_leave_no_event_and_no_state})
