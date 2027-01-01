#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/view/screenframe/screenframe.h"

enum { FLOW_HELD = 2, FLOW_HOLDS_BYTES = 64, FLOW_TARGET_BYTES = 256, FLOW_WORD_BYTES = 32 };
enum { FLOW_PHONES = 8, FLOW_CALLS = 100, FLOW_LOOKS = 200, FLOW_CALM_MS = 5200 };

typedef struct flow_browser {
    const char *token;
    char shown[FLOW_HELD][FLOW_WORD_BYTES];
    char holds[FLOW_HELD][FLOW_HOLDS_BYTES];
    char how[FLOW_WORD_BYTES];
    uint32_t held;
} flow_browser;

static const char FLOW_ON[] = "PAGE_BLOCKS=on\nPAGE_LINKS=keys=https://keys.example.org;site=https://www.example.org\n";
static const int64_t FLOW_NOW = 1800041400;
static char flow_kept[FLOW_PHONES][PAGE_KIT_REPLY_BYTES];
static char flow_setting[2048];

static bool flow_ready(const char *more) {
    int written = snprintf(flow_setting, sizeof flow_setting, "%s%s", FLOW_ON, more);
    return written > 0 && (size_t)written < sizeof flow_setting && page_kit_start(flow_setting) && page_kit_club();
}

static bool flow_word(const char *name, const char *ends, char *into, size_t room) {
    const char *place = strstr(page_kit_reply, name);
    size_t length;
    if (place == NULL) return false;
    place += strlen(name);
    length = strcspn(place, ends);
    if (length == 0 || length >= room) return false;
    memcpy(into, place, length);
    into[length] = '\0';
    return true;
}

static bool flow_hold(flow_browser *browser, uint32_t place, const char *address) {
    char surface[FLOW_WORD_BYTES];
    char stamp[FLOW_WORD_BYTES];
    char weight[FLOW_WORD_BYTES];
    if (!flow_word("\"surface\":\"", "\"", surface, sizeof surface) || !flow_word("\"stamp\":\"", "\"", stamp, sizeof stamp)) return false;
    if (!flow_word("\"weight\":[", "]", weight, sizeof weight)) return false;
    for (char *comma = strchr(weight, ','); comma != NULL; comma = strchr(comma, ',')) *comma = '.';
    (void)snprintf(browser->holds[place], FLOW_HOLDS_BYTES, "%s.%s.%s", surface, stamp, weight);
    (void)snprintf(browser->shown[place], FLOW_WORD_BYTES, "%s", address);
    browser->held = place + 1u;
    return true;
}

static bool flow_asked(flow_browser *browser, const char *address) {
    static char target[FLOW_TARGET_BYTES];
    uint32_t top = browser->held == 0 ? 0 : browser->held - 1u;
    int written;
    if (browser->held == 0) {
        written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    } else {
        written = snprintf(target, sizeof target, "/look?at=%s&from=%s&holds=%s%s%s&wide=412&line=38", address, browser->shown[top], browser->holds[0],
                           browser->held > 1 ? "," : "", browser->held > 1 ? browser->holds[1] : "");
    }
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, browser->token) == 200;
}

static const char *flow_go(flow_browser *browser, const char *address) {
    uint32_t place = 0;
    if (!flow_asked(browser, address) || !flow_word("\"how\":\"", "\"", browser->how, sizeof browser->how)) return "no answer";
    if (strcmp(browser->how, "over") == 0) place = 1;
    if (strcmp(browser->how, "stay") == 0) place = browser->held - 1u;
    return place < FLOW_HELD && flow_hold(browser, place, address) ? browser->how : "not held";
}

static const char *flow_back(flow_browser *browser) {
    if (browser->held < 2) return "nothing below";
    browser->held = 1;
    return flow_go(browser, browser->shown[0]);
}

static const char *flow_missing(const char *text, const char *other) {
    if (!page_kit_says(text)) return text;
    return page_kit_says(other) ? "" : other;
}

static flow_browser *flow_new(const char *token) {
    static flow_browser browser;
    browser = (flow_browser){.token = token};
    return &browser;
}

static void t_a_worker_walks_through_the_pages_and_back(ctest_t *test) {
    flow_browser *phone = flow_new("page02");
    CHECK(test, flow_ready(""));
    CHECK_EQ_U64(test, page_kit_get("/", "page02"), 200);
    CHECK_EQ_STR(test, flow_missing("/club.js\"", ""), "");
    CHECK_EQ_STR(test, flow_go(phone, "/"), "new");
    CHECK_EQ_STR(test, flow_missing("Masks and Mirrors", ""), "");
    CHECK(test, !page_kit_says("Signed in as"));
    CHECK_EQ_STR(test, flow_missing("\"_go./nights\"", ""), "");
    CHECK_EQ_STR(test, flow_go(phone, "/nights"), "new");
    CHECK_EQ_STR(test, flow_missing("Red Thread", "\"/night/2027-01-16\""), "");
    CHECK_EQ_STR(test, flow_go(phone, "/night/2027-01-16"), "over");
    CHECK_EQ_STR(test, flow_missing("\"night_day\":\"2027-01-16\"", "Velvet Saturday"), "");
    CHECK_EQ_STR(test, flow_go(phone, "/night/2027-01-16"), "stay");
    CHECK_EQ_STR(test, flow_back(phone), "stay");
    CHECK(test, page_kit_says("Red Thread") && !page_kit_says("createSurface"));
    CHECK_EQ_STR(test, flow_go(phone, "/"), "new");
    CHECK_EQ_STR(test, flow_missing("Masks and Mirrors", ""), "");
    CHECK(test, clubd_kit_stopped());
}

static bool flow_pressed(char *address, uint32_t button) {
    char part[FLOW_WORD_BYTES];
    const char *place;
    (void)snprintf(part, sizeof part, "\"id\":\"_page__%" PRIu32 "\"", button);
    place = strstr(page_kit_reply, part);
    if (place != NULL) place = strstr(place, "\"name\":\"_go.");
    if (place == NULL) return false;
    place += strlen("\"name\":\"_go.");
    (void)snprintf(address, FLOW_WORD_BYTES, "%.*s", (int)strcspn(place, "\""), place);
    return true;
}

static void t_each_button_of_the_menu_reaches_its_page_and_back_returns(ctest_t *test) {
    static const char *const titles[] = {"\"Masks and Mirrors\"", "\"Nights\"", "\"My shifts\"", "\"title\":\"Bar\"", "\"title\":\"Know-how\""};
    static const char *const addresses[] = {"/", "/nights", "/shifts", "/bar", "/knowhow"};
    flow_browser *phone = flow_new("page02");
    char address[FLOW_WORD_BYTES] = "";
    CHECK(test, flow_ready(""));
    CHECK_EQ_STR(test, flow_go(phone, "/menu"), "new");
    CHECK(test, flow_pressed(address, 0));
    CHECK_EQ_STR(test, address, "/knowhow");
    CHECK(test, !flow_pressed(address, 1));
    for (uint32_t button = 0; button < 5; button++) {
        CHECK_EQ_STR(test, flow_go(phone, addresses[button]), "new");
        CHECK_EQ_STR(test, flow_missing(titles[button], "createSurface"), "");
        CHECK(test, !page_kit_says("no such page") && !page_kit_says("_page__"));
    }
    CHECK_EQ_STR(test, flow_go(phone, "/menu"), "new");
    CHECK_EQ_STR(test, flow_missing("\"_page__0\"", "createSurface"), "");
}

static uint16_t flow_told(const char *target) {
    uint16_t status = page_kit_get(target, "page02");
    bool closed = hostsim_client_end(&clubd_kit_sim, clubd_kit_sim.client_count, hostsim_now(&clubd_kit_sim)) && page_kit_wait() && page_kit_open() == 0;
    return closed ? status : 0;
}

static uint16_t flow_holding(uint32_t components, uint32_t values, uint32_t bytes, uint32_t settings) {
    char target[FLOW_TARGET_BYTES];
    int written = snprintf(target, sizeof target,
                           "/look?at=/&from=/nights&holds=p3.0123456789abcdef.%" PRIu32 ".%" PRIu32 ".%" PRIu32 ".%" PRIu32 "&wide=412&line=38", components,
                           values, bytes, settings);
    return written > 0 && (size_t)written < sizeof target ? flow_told(target) : 0;
}

static void t_a_phone_that_holds_the_heaviest_pages_is_answered(ctest_t *test) {
    CHECK(test, flow_ready(""));
    CHECK_EQ_U64(test, flow_holding(SCREENFRAME_ALL_COMPONENTS, SCREENFRAME_ALL_VALUES, SCREENFRAME_ALL_BYTES, SCREENFRAME_ALL_KEPT), 200);
    CHECK(test, page_kit_says("Masks and Mirrors"));
    CHECK_EQ_U64(test, flow_holding(1, 1, 1, SCREENFRAME_ALL_KEPT + 1), 400);
    CHECK_EQ_U64(test, flow_holding(1, 1, SCREENFRAME_ALL_BYTES + 1, 1), 400);
    CHECK_EQ_U64(test, flow_holding(1, SCREENFRAME_ALL_VALUES + 1, 1, 1), 400);
    CHECK_EQ_U64(test, flow_holding(SCREENFRAME_ALL_COMPONENTS + 1, 1, 1, 1), 400);
}

static void flow_check_refused(ctest_t *test, const char *address) {
    static const char *const refused[] = {"caller02", "wrong_audience", "page_expired", "page_other_key", NULL};
    for (size_t token = 0; token < sizeof refused / sizeof refused[0]; token++) {
        CHECK(test, !flow_asked(flow_new(refused[token]), address));
        CHECK_EQ_STR(test, page_kit_reply, "{}");
    }
}

static void t_who_is_not_known_walks_nowhere(ctest_t *test) {
    static const char *const pages[] = {"/", "/nights", "/night/2027-01-16", "/shifts", "/menu", "/bar", "/bar/group/10", "/bar/101", "/knowhow", "/knowhow/7"};
    CHECK(test, flow_ready(""));
    for (size_t index = 0; index < sizeof pages / sizeof pages[0]; index++) {
        CHECK(test, flow_asked(flow_new("page06"), pages[index]) && page_kit_says("not known here") && !page_kit_says("Masks and Mirrors"));
        CHECK(test, flow_asked(flow_new("page05"), pages[index]) && page_kit_says("not known here") && !page_kit_says("Masks and Mirrors"));
        flow_check_refused(test, pages[index]);
    }
    CHECK_EQ_U64(test, page_kit_people_known(), 5);
}

static void t_somebody_who_leaves_between_two_looks_is_not_known_any_more(ctest_t *test) {
    flow_browser *phone = flow_new("page03");
    CHECK(test, flow_ready(""));
    CHECK_EQ_STR(test, flow_go(phone, "/shifts"), "new");
    CHECK(test, page_kit_says("Velvet Saturday"));
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":3"));
    CHECK(test, flow_asked(phone, "/shifts") && page_kit_says("not known here") && !page_kit_says("Velvet Saturday"));
}

static void t_the_pages_run_beside_the_key_page(ctest_t *test) {
    flow_browser *phone = flow_new("page02");
    CHECK(test, flow_ready(keys_kit_lines));
    CHECK_EQ_U64(test, kit_said("serving keys"), 1);
    CHECK_EQ_U64(test, kit_said("serving pages"), 1);
    CHECK_EQ_STR(test, flow_go(phone, "/"), "new");
    CHECK_EQ_STR(test, flow_go(phone, "/nights"), "new");
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK_EQ_STR(test, flow_go(phone, "/nights"), "stay");
}

static void t_a_restart_in_the_middle_goes_on_with_what_the_phone_holds(ctest_t *test) {
    flow_browser *phone = flow_new("page02");
    uint32_t client;
    CHECK(test, flow_ready(""));
    CHECK_EQ_STR(test, flow_go(phone, "/nights"), "new");
    CHECK_EQ_STR(test, flow_go(phone, "/night/2027-01-15"), "over");
    clubd_kit_sim.client_count = 0;
    client = page_kit_ask("/look?at=/shifts&wide=412&line=38", "page02");
    for (uint32_t turn = 0; turn < 3; turn++) CHECK_EQ_I64(test, hostsim_turn(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK(test, clubd_kit_stopped());
    CHECK_EQ_U64(test, hostsim_answer_of(&clubd_kit_sim, client).len, 0);
    CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK(test, page_kit_wait());
    CHECK_EQ_STR(test, flow_go(phone, "/night/2027-01-15"), "stay");
    CHECK(test, page_kit_says("Masks and Mirrors"));
    CHECK_EQ_STR(test, flow_back(phone), "stay");
}

static const char *const flow_phone_targets[FLOW_PHONES] = {
    "/look?at=/&wide=412&line=38", "/look?at=/nights&wide=412&line=38", "/look?at=/shifts&wide=412&line=38", "/look?at=/shifts&wide=412&line=38",
    "/look?at=/menu&wide=412&line=38", "/look?at=/night/2027-01-16&wide=412&line=38", "/look?at=/&wide=412&line=38", "/look?at=/menu&wide=412&line=38"};
static const char *const flow_phone_tokens[FLOW_PHONES] = {"page01", "page02", "page02", "page03", "page04", "page03", "page06", "page01"};

static uint32_t flow_call(uint32_t round) {
    static const char *const callers[] = {"caller02", "caller03"};
    hostsim_request request = {.token = hostsim_token(callers[round % 2u]), .body = core_str_from_cstr(
        "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"shifts\",\"arguments\":{\"action\":\"mine\"}}}")};
    return hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
}

static bool flow_call_right(uint32_t client, uint32_t round) {
    return clubd_kit_answer_has(client, "Velvet Saturday") == (round % 2u == 1u) && clubd_kit_answer_has(client, "Masks and Mirrors") == (round % 2u == 0);
}

static bool flow_round(uint32_t round, uint32_t phones) {
    uint32_t called;
    clubd_kit_sim.client_count = 0;
    hostsim_wall_set(&clubd_kit_sim, FLOW_NOW);
    for (uint32_t phone = 0; phone < phones; phone++) (void)page_kit_ask(flow_phone_targets[phone], flow_phone_tokens[phone]);
    called = flow_call(round);
    if (hostsim_run_for(&clubd_kit_sim, FLOW_CALM_MS) != HOSTSIM_RUNNING || !flow_call_right(called, round)) return false;
    for (uint32_t phone = 0; phone < phones; phone++) {
        if (page_kit_status(phone + 1u) != 200) return false;
        if (round == 0) memcpy(flow_kept[phone], page_kit_reply, sizeof page_kit_reply);
        if (strcmp(flow_kept[phone], page_kit_reply) != 0) return false;
    }
    return true;
}

static void t_eight_phones_beside_a_hundred_calls_get_their_own_answers(ctest_t *test) {
    CHECK(test, flow_ready(""));
    for (uint32_t round = 0; round < FLOW_CALLS; round++) CHECK(test, flow_round(round, FLOW_PHONES));
    CHECK(test, strstr(flow_kept[2], "\"position_name\":\"Bar\"") != NULL && strstr(flow_kept[3], "\"position_name\":\"Bar\"") == NULL);
    CHECK(test, strstr(flow_kept[3], "\"position_name\":\"Door\"") != NULL);
    CHECK(test, strstr(flow_kept[7], "keys.example.org") != NULL && strstr(flow_kept[4], "keys.example.org") == NULL);
    CHECK_EQ_U64(test, page_kit_open(), 0);
}

static bool flow_run(uint32_t phones, page_kit_record *record) {
    if (!flow_ready("")) return false;
    for (uint32_t round = 0; round < FLOW_LOOKS / FLOW_PHONES; round++) {
        if (!flow_round(round, phones)) return false;
    }
    return page_kit_stop(record);
}

static void t_two_hundred_looks_leave_every_system_as_it_was(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, flow_run(0, &without));
    CHECK(test, flow_run(FLOW_PHONES, &with));
    CHECK(test, without.next_seq[0] > 1 && without.log_bytes > 0 && without.state_count > 20);
    CHECK_EQ_MEM(test, &with, sizeof with, &without, sizeof without);
    CHECK_EQ_U64(test, keys_kit_found("caller06") + keys_kit_found("wide=412") + keys_kit_found("/night/2027-01-16"), 0);
}

static void t_the_page_and_its_files_stand_alone(ctest_t *test) {
    static const char *const targets[] = {"/", "/night/2027-01-15", "/app/000000000000/pages.js"};
    static const char *const lines[] = {"Cross-Origin-Embedder-Policy: require-corp\r\n", "Cross-Origin-Opener-Policy: same-origin\r\n",
                                        "Cross-Origin-Resource-Policy: same-origin\r\n"};
    CHECK(test, flow_ready(""));
    for (uint32_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        const uint32_t client = page_kit_ask(targets[index], "page01");
        CHECK(test, client != 0 && page_kit_wait());
        CHECK_EQ_U64(test, page_kit_status(client), 200);
        for (uint32_t line = 0; line < sizeof lines / sizeof lines[0]; line++) CHECK(test, page_kit_sent(client, lines[line]));
    }
}

CTEST_SUITE("clubd_page_flow", {"the_page_and_its_files_stand_alone", t_the_page_and_its_files_stand_alone},
            {"a_worker_walks_through_the_pages_and_back", t_a_worker_walks_through_the_pages_and_back},
            {"each_button_of_the_menu_reaches_its_page_and_back_returns", t_each_button_of_the_menu_reaches_its_page_and_back_returns},
            {"a_phone_that_holds_the_heaviest_pages_is_answered", t_a_phone_that_holds_the_heaviest_pages_is_answered},
            {"who_is_not_known_walks_nowhere", t_who_is_not_known_walks_nowhere},
            {"somebody_who_leaves_between_two_looks_is_not_known_any_more", t_somebody_who_leaves_between_two_looks_is_not_known_any_more},
            {"the_pages_run_beside_the_key_page", t_the_pages_run_beside_the_key_page},
            {"a_restart_in_the_middle_goes_on_with_what_the_phone_holds", t_a_restart_in_the_middle_goes_on_with_what_the_phone_holds},
            {"eight_phones_beside_a_hundred_calls_get_their_own_answers", t_eight_phones_beside_a_hundred_calls_get_their_own_answers},
            {"two_hundred_looks_leave_every_system_as_it_was", t_two_hundred_looks_leave_every_system_as_it_was})
