#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screenframe/screenframe.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

enum { MONEY_PATH_BYTES = 128, MONEY_REPLY_MOST = 8192, MONEY_KEPT_MOST = SCREENFRAME_ROOM_KEPT, MONEY_BUTTONS = 1000 };

static const char MONEY_VIEWED[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static const char MONEY_NONE[] = "There is no such page for you.";
static const char MONEY_WAY[] = "\"to_sold\":\"/night/2027-01-13/money\"";
static const char MONEY_SUM[] = "\"bar_cents\":70000,\"door_cents\":28000,\"other_cents\":0,";
static const char MONEY_ABOUT[] = "VAT included";
static const char *const MONEY_ROW[] = {"\"to_sold\":\"", "2027-01-13/money"};

static bool money_entered(void) {
    if (!page_kit_start(MONEY_VIEWED) || !page_kit_club()) return false;
    return keys_kit_call("caller01", "money", "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":700,\"door\":280");
}

static bool money_stage(void) {
    if (!money_entered()) return false;
    money_sales_shared_sales *sales = (money_sales_shared_sales *)(uintptr_t)clubd_page_state(
        &clubd_kit_sim.memory.pages.ports, "money.sales_shared", sizeof(money_sales_shared_sales));
    if (sales == NULL || sales->n_nights != 1) return false;
    mix_sales_book *book = (mix_sales_book *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "mix.book",
                                                                        sizeof(mix_sales_book));
    if (book == NULL) return false;
    sales->nights[0].source = MONEY_SOURCE_RECEIPTS;
    book->nights[sales->nights[0].night % MIX_SALES_NIGHTS] = (mix_sales_night){.night = sales->nights[0].night, .receipts = 1};
    return true;
}

static void money_admit_viewer(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static uint16_t money_get(const char *address, const char *token) {
    char target[MONEY_PATH_BYTES];
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    return page_kit_get(target, token);
}

static bool money_says_nothing_of_the_row(void) {
    for (size_t index = 0; index < sizeof MONEY_ROW / sizeof MONEY_ROW[0]; index++) {
        if (page_kit_says(MONEY_ROW[index])) return false;
    }
    return true;
}

static void t_the_owner_goes_from_the_night_to_its_money(ctest_t *test) {
    CHECK(test, money_stage());
    CHECK_EQ_U64(test, money_get("/night/2027-01-13", "page01"), 200);
    CHECK(test, page_kit_says(MONEY_SUM) && page_kit_says(MONEY_ABOUT) && page_kit_says(MONEY_WAY));
    CHECK(test, page_kit_says("/night/2027-01-13/money"));
    CHECK(test, !page_kit_says("What the bar sold") && !page_kit_says("Tickets\""));
}

static bool money_titled_once(void) {
    return page_kit_says("Money, Wed 13 January") && !page_kit_says("### Money\"");
}

static bool money_lights_money(void) {
    bool narrow = page_kit_says("\"nav\":{\"route\":\"/money\"}");
    return page_kit_get("/look?at=/night/2027-01-13/money&wide=1200&line=38", "page01") == 200 && narrow &&
           page_kit_says("\"nav\":{\"route\":\"/money\"}");
}

static bool money_titled_and_lit(void) {
    return money_titled_once() && money_lights_money();
}

static void t_the_money_page_has_the_way_back_and_both_cards(ctest_t *test) {
    CHECK(test, money_stage());
    CHECK_EQ_U64(test, money_get("/night/2027-01-13/money", "page01"), 200);
    CHECK(test, page_kit_says(MONEY_SUM) && page_kit_says(MONEY_ABOUT) && !page_kit_says(MONEY_WAY));
    CHECK(test, page_kit_says("What the bar sold") && page_kit_says("Tickets"));
    CHECK(test, page_kit_says("\"_back./night/2027-01-13\"") && !page_kit_says("_back./night/{night}"));
    CHECK(test, money_titled_and_lit());
}

static void t_a_night_entered_by_hand_has_no_row(ctest_t *test) {
    CHECK(test, money_entered());
    CHECK_EQ_U64(test, money_get("/night/2027-01-13", "page01"), 200);
    CHECK(test, page_kit_says(MONEY_SUM) && money_says_nothing_of_the_row());
    CHECK_EQ_U64(test, money_get("/night/2027-01-13/money", "page01"), 200);
    CHECK(test, page_kit_says(MONEY_SUM) && page_kit_says("What the bar sold") && !page_kit_says(MONEY_NONE));
}

static void t_only_an_owner_gets_the_row_and_its_data(ctest_t *test) {
    static const char *const staff[] = {"page02", "page03"};
    CHECK(test, money_stage());
    CHECK_EQ_U64(test, money_get("/night/2027-01-13", "page01"), 200);
    for (size_t index = 0; index < sizeof MONEY_ROW / sizeof MONEY_ROW[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(MONEY_ROW[index]) ? "" : MONEY_ROW[index], "");
    }
    for (size_t token = 0; token < sizeof staff / sizeof staff[0]; token++) {
        CHECK_EQ_U64(test, money_get("/night/2027-01-13", staff[token]), 200);
        CHECK(test, money_says_nothing_of_the_row());
    }
    money_admit_viewer();
    CHECK_EQ_U64(test, money_get("/night/2027-01-13", "service_reader"), 200);
    CHECK(test, page_kit_says(MONEY_SUM) && page_kit_says(MONEY_ABOUT) && money_says_nothing_of_the_row());
}

static bool money_same_but_route(const char *reply, const char *none, const char *address) {
    static char normalized[PAGE_KIT_REPLY_BYTES];
    char route[MONEY_PATH_BYTES];
    const char *body = strchr(reply, '\n');
    const char *none_body = strchr(none, '\n');
    const char *found;
    if (body == NULL || none_body == NULL) return false;
    if (strcmp(body, none_body) == 0) return true;
    (void)snprintf(route, sizeof route, "\"route\":\"%s\"", address);
    found = strstr(body, route);
    if (found == NULL) return false;
    (void)snprintf(normalized, sizeof normalized, "%.*s\"route\":\"/cases/12\"%s", (int)(found - body), body,
                   found + strlen(route));
    return strcmp(normalized, none_body) == 0;
}

static bool money_is_closed(const char *address, const char *token) {
    static char none[PAGE_KIT_REPLY_BYTES];
    if (money_get("/cases/12", token) != 200 || !page_kit_says(MONEY_NONE)) return false;
    memcpy(none, page_kit_reply, sizeof none);
    if (money_get(address, token) != 200) return false;
    return money_same_but_route(page_kit_reply, none, address);
}

static void money_check_closed(ctest_t *test, const char *token) {
    static const char *const addresses[] = {"/night/2027-01-13/money", "/night/2029-02-11/money", "/night/2027-13-45/money",
                                            "/night/rubbish/money", "/night/2027-01-13/money/more"};
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        CHECK_EQ_STR(test, money_is_closed(addresses[index], token) ? "" : addresses[index], "");
    }
}

static void t_nobody_else_gets_the_page_whether_the_night_is_there_or_not(ctest_t *test) {
    CHECK(test, money_stage());
    money_check_closed(test, "page02");
    money_check_closed(test, "page03");
    CHECK_EQ_U64(test, money_get("/night/2027-13-45/money", "page01"), 200);
    CHECK(test, page_kit_says(MONEY_NONE));
    money_admit_viewer();
    money_check_closed(test, "service_reader");
}

static void t_an_unknown_and_a_former_person_get_one_sentence(ctest_t *test) {
    static const char *const tokens[] = {"page06", "page05"};
    CHECK(test, money_stage());
    for (size_t index = 0; index < sizeof tokens / sizeof tokens[0]; index++) {
        CHECK_EQ_U64(test, money_get("/night/2027-01-13/money", tokens[index]), 200);
        CHECK(test, page_kit_says("This sign-in is not known here. Ask an owner of the club."));
        CHECK(test, !page_kit_says(MONEY_SUM) && !page_kit_says("money_night"));
    }
}

static uint32_t money_kept(void) {
    const char *from = strstr(page_kit_reply, "\"weight\":[");
    uint32_t value = 0;
    for (uint32_t comma = 0; from != NULL && comma < 3; comma++) from = strchr(from + 1, ',');
    for (from = from == NULL ? "" : from + 1; *from >= '0' && *from <= '9'; from++) value = value * 10 + (uint32_t)(*from - '0');
    return value;
}

static void t_both_pages_fit_with_room_for_the_buttons(ctest_t *test) {
    static const char *const pages[] = {"/night/2027-01-13", "/night/2027-01-13/money"};
    static const uint32_t widths[] = {412, 1200, 1600};
    CHECK(test, money_stage());
    for (size_t page = 0; page < 2; page++) {
        for (size_t width = 0; width < 3; width++) {
            char target[MONEY_PATH_BYTES];
            (void)snprintf(target, sizeof target, "/look?at=%s&wide=%u&line=38", pages[page], widths[width]);
            CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
            CHECK(test, !page_kit_says("too long"));
            CHECK(test, money_kept() > 0 && money_kept() + MONEY_BUTTONS <= MONEY_KEPT_MOST);
            (void)fprintf(stderr, "kept %s %u %u\n", pages[page], widths[width], money_kept());
        }
    }
}

static bool money_stands_between(const char *first, const char *middle, const char *last) {
    const char *before = strstr(page_kit_reply, first);
    const char *found = strstr(page_kit_reply, middle);
    const char *after = strstr(page_kit_reply, last);
    return before != NULL && found != NULL && after != NULL && before < found && found < after;
}

static void money_check_month_closed(ctest_t *test, const char *token) {
    static const char *const addresses[] = {"/money", "/money/2027-01", "/money/2027-13", "/money/2027-01/more"};
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        CHECK_EQ_STR(test, money_is_closed(addresses[index], token) ? "" : addresses[index], "");
    }
}

static void t_only_an_owner_gets_the_month_and_its_place_in_the_bar(ctest_t *test) {
    CHECK(test, money_stage());
    CHECK_EQ_U64(test, money_get("/money/2027-01", "page01"), 200);
    CHECK(test, page_kit_says("January 2027") && page_kit_says("The nights") && page_kit_says("Came in"));
    CHECK(test, money_stands_between("\"_go./nights\"", "\"_go./money\"", "\"_go./bar\""));
    CHECK_EQ_U64(test, money_get("/", "page02"), 200);
    CHECK(test, !page_kit_says("\"_go./money\""));
    money_check_month_closed(test, "page02");
    money_check_month_closed(test, "page03");
    money_admit_viewer();
    money_check_month_closed(test, "service_reader");
}

static void t_a_month_page_that_is_off_leaves_the_bar(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\nPAGE_OFF=/money/{month}\n") && page_kit_club());
    CHECK_EQ_U64(test, money_get("/", "page01"), 200);
    CHECK(test, page_kit_says("\"_go./nights\"") && !page_kit_says("\"_go./money\""));
    money_check_month_closed(test, "page01");
}

static const void *money_state(void *context, const char *name, size_t bytes) {
    return clubd_page_state(context, name, bytes);
}

static bool money_december(uint32_t local_s, bool owner, face_day_answer *answer) {
    static face_day_scratch scratch;
    static char room[4096];
    core_arena_t arena;
    int32_t first_of_january = 0;
    face_day_from from = {.context = &clubd_kit_sim.memory.pages.ports, .state = money_state, .scratch = &scratch};
    face_day_ask ask = {.look = &club_look_money_month, .rows = 1, .person = 1, .owner = owner, .costs = true};
    if (!eutime_day_from_text(core_str_from_cstr("2027-01-01"), &first_of_january)) return false;
    ask.now_utc = eutime_local_to_utc(first_of_january, (int32_t)local_s, MONEY_SALES_SHARED_UTC_OFFSET_S);
    if (!core_arena_init(&arena, room, sizeof room)) return false;
    if (json_parse(&arena, core_str_from_cstr("{\"month\":\"2026-12\"}"), NULL, (json_output_t){&ask.arguments, NULL}) != JSON_OK) return false;
    return face_collect_day(&from, &ask, answer);
}

static bool money_december_has_a_month_after(uint32_t local_s, bool *after) {
    static unsigned char place[24576];
    face_day_answer answer = {.place = place, .capacity = sizeof place};
    if (!money_december(local_s, true, &answer)) return false;
    *after = false;
    for (uint32_t index = 0; index + 5u <= answer.bytes; index++) *after = *after || memcmp(place + index, "after", 5u) == 0;
    return true;
}

static void t_only_an_owner_gets_the_figures_of_a_month_asked_for_directly(ctest_t *test) {
    static unsigned char place[24576];
    face_day_answer answer = {.place = place, .capacity = sizeof place};
    CHECK(test, money_stage());
    CHECK(test, money_december(14u * 3600u, true, &answer) && answer.bytes > 0u);
    answer = (face_day_answer){.place = place, .capacity = sizeof place};
    memset(place, 0, sizeof place);
    CHECK(test, !money_december(14u * 3600u, false, &answer));
    CHECK_EQ_U64(test, answer.bytes, 0);
    CHECK_EQ_U64(test, place[0], 0);
}

static void t_at_two_at_night_the_last_night_of_december_still_runs(ctest_t *test) {
    bool after = true;
    CHECK(test, money_stage());
    CHECK(test, money_december_has_a_month_after(2u * 3600u, &after));
    CHECK(test, !after);
    CHECK(test, money_december_has_a_month_after(14u * 3600u, &after));
    CHECK(test, after);
}

CTEST_SUITE("page_money", {"the_owner_goes_from_the_night_to_its_money", t_the_owner_goes_from_the_night_to_its_money},
            {"the_money_page_has_the_way_back", t_the_money_page_has_the_way_back_and_both_cards},
            {"a_night_entered_by_hand_has_no_row", t_a_night_entered_by_hand_has_no_row},
            {"only_an_owner_gets_the_row_and_its_data", t_only_an_owner_gets_the_row_and_its_data},
            {"nobody_else_gets_the_page", t_nobody_else_gets_the_page_whether_the_night_is_there_or_not},
            {"an_unknown_and_a_former_person_get_one_sentence", t_an_unknown_and_a_former_person_get_one_sentence},
            {"both_pages_fit_with_room_for_the_buttons", t_both_pages_fit_with_room_for_the_buttons},
            {"only_an_owner_gets_the_month", t_only_an_owner_gets_the_month_and_its_place_in_the_bar},
            {"only_an_owner_gets_the_figures_directly", t_only_an_owner_gets_the_figures_of_a_month_asked_for_directly},
            {"a_month_page_that_is_off_leaves_the_bar", t_a_month_page_that_is_off_leaves_the_bar},
            {"at_two_at_night_december_still_runs", t_at_two_at_night_the_last_night_of_december_still_runs})
