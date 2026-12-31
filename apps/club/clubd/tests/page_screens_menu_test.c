#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_screens.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { MENU_TARGET_BYTES = 128, MENU_LOOKS = 4, MENU_STEPS = 512, MENU_SEATS = 3, MENU_OPEN_STEPS = 3, MENU_REST_MS = 61000 };

static const char menu_shifts[] = "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"says\":\"Every hour of yours\","
                                  "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"help\",\"with\":{\"page\":\"money\",\"place\":4}},"
                                  "\"blocks\":[{\"block\":\"my_shifts\"}]}";
static const char menu_bar_gone[] = "{\"name\":\"bar\",\"title\":\"Bar\",\"address\":\"/bar\",\"need\":[\"basic\"],\"blocks\":[{\"block\":\"categories\"}]}";
static const char menu_new_page[] = "{\"name\":\"plans\",\"title\":\"Plans\",\"address\":\"/plans\",\"says\":\"What comes next\",\"need\":[\"basic\"],"
                                    "\"menu\":{\"place\":2,\"icon\":\"event\"},\"blocks\":[{\"block\":\"earlier_nights\"}]}";
static const char menu_moved[] = "{\"name\":\"plans\",\"title\":\"Plans\",\"address\":\"/ideas\",\"need\":[\"basic\"],"
                                 "\"menu\":{\"place\":2,\"icon\":\"event\"},\"blocks\":[{\"block\":\"earlier_nights\"}]}";
static const char menu_closed[] = "{\"name\":\"knowhow\",\"title\":\"Know-how\",\"address\":\"/knowhow\",\"need\":[\"owner\"],"
                                  "\"menu\":{\"place\":6,\"icon\":\"help\"},\"blocks\":[{\"block\":\"articles\"}]}";

static const char menu_open_money[] = "{\"name\":\"money\",\"title\":\"Open to all\",\"address\":\"/money\",\"need\":[\"basic\"],"
                                      "\"menu\":{\"place\":3,\"icon\":\"payment\"},\"blocks\":[{\"block\":\"month_left\"}]}";
static const char menu_other_blocks[] = "{\"name\":\"shifts\",\"title\":\"My shifts\",\"address\":\"/shifts\",\"need\":[\"basic\"],"
                                        "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"categories\"}]}";

typedef struct menu_ask {
    const char *address;
    const char *token;
    uint32_t wide;
} menu_ask;

typedef struct menu_case {
    const char *name;
    const char *document;
    menu_ask tries[MENU_LOOKS];
    menu_ask stands[MENU_LOOKS];
    bool new_page;
} menu_case;

static char menu_first[MENU_LOOKS][PAGE_KIT_REPLY_BYTES];
static char menu_second[MENU_LOOKS][PAGE_KIT_REPLY_BYTES];

static bool menu_between(const char *first, const char *last, char *kept) {
    const char *start = strstr(page_kit_reply, first);
    const char *end = start == NULL ? NULL : strstr(start, last);
    if (end == NULL) return false;
    memset(kept, 0, PAGE_KIT_REPLY_BYTES);
    memcpy(kept, start, (size_t)(end - start));
    return true;
}

static bool menu_of(const menu_ask *ask, char *kept) {
    static char target[MENU_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%u&line=38", ask->address, (unsigned)ask->wide);
    if (written <= 0 || (size_t)written >= sizeof target || page_kit_get(target, ask->token) != 200) return false;
    return menu_between("{\"id\":\"_menu\"", "{\"id\":\"_state\"", kept);
}

static void menu_cut(char *text, const char *first, const char *last) {
    for (char *start = strstr(text, first); start != NULL; start = strstr(start, first)) {
        const char *end = strstr(start + strlen(first), last);
        if (end == NULL) return;
        memmove(start, end + strlen(last), strlen(end + strlen(last)) + 1);
    }
}

static void menu_unmarked(char kept[MENU_LOOKS][PAGE_KIT_REPLY_BYTES]) {
    for (size_t index = 0; index < MENU_LOOKS; index++) {
        char *strip = strstr(kept[index], "{\"id\":\"_try");
        if (strip != NULL) strip[0] = '\0';
        menu_cut(kept[index], ",\"badge\":\"\u2022\",\"@accessibility\":{\"label\":\"", ", changed\"}");
    }
}

static void menu_all(ctest_t *test, const menu_ask asks[MENU_LOOKS], char kept[MENU_LOOKS][PAGE_KIT_REPLY_BYTES]) {
    for (size_t index = 0; index < MENU_LOOKS; index++) CHECK_EQ_STR(test, menu_of(&asks[index], kept[index]) ? "" : asks[index].address, "");
}

static void menu_same(ctest_t *test) {
    for (size_t index = 0; index < MENU_LOOKS; index++) CHECK_EQ_STR(test, menu_first[index], menu_second[index]);
}

static bool menu_in_order(const char *menu, const char *one, const char *other) {
    const char *first = strstr(menu, one);
    return first != NULL && strstr(first, other) != NULL;
}

static bool menu_tried(const char *name, const char *document) {
    return page_screens_try("page", name, document);
}

static bool menu_start(const menu_case *one) {
    return one->new_page ? page_ask_start("PAGE_BLOCKS=on\nPAGE_PRESS=screens\n") : page_screens_start();
}

static bool menu_keep(const menu_case *one) {
    static const char press[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
    if (!one->new_page) return page_screens_keep(1);
    if (page_ask_send(press, "page01") != 200 || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_yes(page_ask_number, "page01") == 200;
}

static void menu_keep_shows_the_same(ctest_t *test, const menu_case *one) {
    CHECK(test, menu_start(one));
    menu_all(test, one->stands, menu_first);
    CHECK_EQ_STR(test, menu_tried(one->name, one->document) ? "tried" : keys_kit_reply, "tried");
    menu_all(test, one->stands, menu_second);
    menu_same(test);
    menu_all(test, one->tries, menu_first);
    menu_all(test, one->stands, menu_second);
    for (size_t index = 0; index < MENU_LOOKS; index++) CHECK(test, strcmp(menu_first[index], menu_second[index]) != 0);
    menu_unmarked(menu_first);
    CHECK(test, menu_keep(one));
    CHECK(test, hostsim_run_for(&clubd_kit_sim, MENU_REST_MS) == HOSTSIM_RUNNING);
    menu_all(test, one->stands, menu_second);
    menu_same(test);
}

static void t_a_try_shows_place_icon_title_and_words_of_the_menu(ctest_t *test) {
    static const menu_case one = {.name = "shifts", .document = menu_shifts,
                                  .tries = {{"/shifts?try=1", "page01", 390}, {"/shifts?try=1", "page01", 1280},
                                             {"/menu?try=1", "page01", 390}, {"/nights?try=1", "page01", 1280}},
                                  .stands = {{"/shifts", "page01", 390}, {"/shifts", "page01", 1280},
                                             {"/menu", "page01", 390}, {"/nights", "page01", 1280}}};
    menu_keep_shows_the_same(test, &one);
    CHECK(test, menu_in_order(menu_first[0], "\"label\":\"Money\"", "\"label\":\"Working times\",\"icon\":\"help\""));
    CHECK(test, menu_in_order(menu_first[1], "\"label\":\"Working times\"", "\"label\":\"Bar\""));
    CHECK(test, strstr(menu_first[0], "\"label\":\"Bar\"") == NULL);
}

static void t_a_try_shows_a_page_that_leaves_the_menu(ctest_t *test) {
    static const menu_case one = {.name = "bar", .document = menu_bar_gone,
                                  .tries = {{"/bar?try=1", "page01", 390}, {"/bar?try=1", "page01", 1280},
                                             {"/menu?try=1", "page01", 390}, {"/?try=1", "page01", 390}},
                                  .stands = {{"/bar", "page01", 390}, {"/bar", "page01", 1280},
                                             {"/menu", "page01", 390}, {"/", "page01", 390}}};
    menu_keep_shows_the_same(test, &one);
    CHECK(test, strstr(menu_first[1], "\"label\":\"Bar\"") == NULL);
}

static void t_a_try_shows_a_new_page_in_the_menu(ctest_t *test) {
    static const menu_case one = {.name = "plans", .document = menu_new_page, .new_page = true,
                                  .tries = {{"/plans?try=1", "page01", 390}, {"/plans?try=1", "page01", 1280},
                                             {"/menu?try=1", "page01", 390}, {"/nights?try=1", "page01", 390}},
                                  .stands = {{"/plans", "page01", 390}, {"/plans", "page01", 1280},
                                             {"/menu", "page01", 390}, {"/nights", "page01", 390}}};
    static const page_screens_look_case looks[] = {{"/plans?try=1", "page01", "Earlier nights", "There is no such page"},
                                                   {"/plans", "page01", "There is no such page", "Earlier nights"},
                                                   {"/plans?try=1", "page02", "There is no such page", "Plans"}};
    menu_keep_shows_the_same(test, &one);
    CHECK(test, menu_in_order(menu_first[0], "\"route\":\"/plans\"", "\"label\":\"Money\""));
    CHECK(test, page_screens_start() && menu_tried("plans", menu_new_page));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_try_moves_a_page_to_another_address(ctest_t *test) {
    static const menu_case one = {.name = "plans", .document = menu_new_page, .new_page = true};
    static const page_screens_look_case looks[] = {{"/ideas?try=2", "page01", "Earlier nights", "There is no such page"},
                                                   {"/plans?try=2", "page01", "There is no such page", "Earlier nights"},
                                                   {"/menu?try=2", "page01", "\"route\":\"/ideas\"", "\"route\":\"/plans\""},
                                                   {"/menu", "page01", "\"route\":\"/plans\"", "\"route\":\"/ideas\""},
                                                   {"/plans", "page02", "Earlier nights", "There is no such page"},
                                                   {"/ideas?try=2", "page02", "There is no such page", "Earlier nights"}};
    CHECK(test, menu_start(&one) && menu_tried(one.name, one.document) && menu_keep(&one));
    CHECK(test, hostsim_run_for(&clubd_kit_sim, MENU_REST_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_STR(test, page_screens_change("page", one.name, menu_moved, 1) ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_try_lights_its_own_entry(ctest_t *test) {
    static const page_screens_look_case looks[] = {{"/nights?try=1", "page01", "\"nav\":{\"route\":\"/nights\"}", "\"nav\":{\"route\":\"/menu\"}"},
                                                   {"/?try=1", "page01", "\"nav\":{\"route\":\"/\"}", "\"nav\":{\"route\":\"/menu\"}"}};
    CHECK(test, page_screens_start() && menu_tried("shifts", menu_shifts));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_try_reads_what_its_own_blocks_ask_for(ctest_t *test) {
    static const page_screens_look_case looks[] = {{"/shifts?try=1", "page01", "\"_state\":[]", "could not be read"}};
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, menu_tried("shifts", menu_other_blocks) ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, looks, 1);
}

static void t_nobody_else_sees_the_menu_of_a_try(ctest_t *test) {
    static const menu_ask looks[] = {{"/shifts?try=1", "page02", 390}, {"/nights?try=1", "page02", 1280},
                                     {"/shifts", "page01", 390}, {"/menu?try=1", "page04", 390}};
    CHECK(test, page_screens_start());
    menu_all(test, looks, menu_first);
    CHECK(test, menu_tried("shifts", menu_shifts) && menu_tried("knowhow", menu_closed));
    for (uint32_t turn = 0; turn < 2; turn++) {
        CHECK(test, page_screens_shows("/shifts?try=1", "page01", "Working times"));
        menu_all(test, looks, menu_second);
        menu_same(test);
    }
    CHECK(test, page_screens_shows("/nights?try=2", "page02", "/knowhow"));
}

static const screenbook_book *menu_book(void) {
    uint32_t bytes = 0;
    const screenbook_book *book = hostsim_state(&clubd_kit_sim, CLUB_SCREENS, screenbook_state_name, &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool menu_money_leads(uint32_t person, uint8_t flags) {
    const may_person who = {.person = person, .flags = flags};
    const may_asking asking = {.person = &who, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    return clubd_plan_leads(&asking, clubd_plan_row("money"));
}

static void t_a_try_opens_no_way_to_a_page_that_is_closed(ctest_t *test) {
    const screenbook_asker owner = {.person = 1, .owner = true};
    clubd_try tried;
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, menu_tried("money", menu_open_money) ? "tried" : keys_kit_reply, "tried");
    clubd_try_read(&tried, menu_book(), &owner, core_str_from_cstr("/money?try=1"));
    CHECK(test, clubd_plan_fresh(menu_book()));
    clubd_plan_look(&tried);
    CHECK_EQ_STR(test, clubd_plan_row("money")->title, "Open to all");
    CHECK(test, menu_money_leads(1, MAY_IS_ACTIVE | MAY_IS_OWNER));
    CHECK(test, !menu_money_leads(2, MAY_IS_ACTIVE));
    clubd_plan_looked();
    CHECK_EQ_STR(test, clubd_plan_row("money")->title, "Money");
}

static const pageserve_asks *menu_asks(void) {
    return &clubd_blocks_page.asks;
}

typedef struct menu_seat {
    const char *address;
    uint32_t person;
    core_buf_t out;
    pageserve_step step;
    char lines[PAGE_KIT_REPLY_BYTES];
    char alone[PAGE_KIT_REPLY_BYTES];
} menu_seat;

static menu_seat menu_seats[MENU_SEATS] = {{.address = "/shifts?try=1", .person = 1},
                                           {.address = "/shifts?try=2", .person = 1},
                                           {.address = "/shifts", .person = 2}};

static bool menu_begin(uint32_t place) {
    menu_seat *seat = &menu_seats[place];
    const char *email = seat->person == 1 ? "caller01@example.org" : "caller02@example.org";
    const pageserve_ask ask = {.address = core_str_from_cstr(seat->address), .email = core_str_from_cstr(email),
                               .person = {.number = seat->person, .standing = PAGESERVE_KNOWN}, .wide = 390, .line = 38,
                               .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(seat->lines, 0, sizeof seat->lines);
    seat->step = PAGESERVE_MORE;
    menu_asks()->ops->turn_to(menu_asks()->context, place);
    return core_buf_init(&seat->out, seat->lines, sizeof seat->lines - 1u) && menu_asks()->ops->begin(menu_asks()->context, &ask);
}

static void menu_step(uint32_t place) {
    menu_seat *seat = &menu_seats[place];
    if (seat->step != PAGESERVE_MORE) return;
    menu_asks()->ops->turn_to(menu_asks()->context, place);
    seat->step = menu_asks()->ops->step(menu_asks()->context, &seat->out);
}

static bool menu_end(uint32_t place) {
    for (uint32_t count = 0; count < MENU_STEPS && menu_seats[place].step == PAGESERVE_MORE; count++) menu_step(place);
    return menu_seats[place].step == PAGESERVE_DONE;
}

static bool menu_has(const char *lines, const char *shown, const char *hidden) {
    static char label[MENU_TARGET_BYTES];
    (void)snprintf(label, sizeof label, "\"label\":\"%s\"", shown);
    bool there = strstr(lines, label) != NULL;
    (void)snprintf(label, sizeof label, "\"label\":\"%s\"", hidden);
    return there && strstr(lines, label) == NULL;
}

static bool menu_two_tries(void) {
    return page_screens_start() && menu_tried("shifts", menu_shifts) && menu_tried("bar", menu_bar_gone);
}

static bool menu_each_alone(void) {
    for (uint32_t place = 0; place < MENU_SEATS; place++) {
        if (!menu_begin(place) || !menu_end(place)) return false;
        memcpy(menu_seats[place].alone, menu_seats[place].lines, sizeof menu_seats[place].alone);
    }
    return true;
}

static void menu_as_alone(ctest_t *test) {
    for (uint32_t place = 0; place < MENU_SEATS; place++) {
        CHECK_EQ_U64(test, menu_seats[place].step, PAGESERVE_DONE);
        CHECK_EQ_STR(test, menu_seats[place].lines, menu_seats[place].alone);
    }
}

static void t_looks_with_two_tries_and_none_step_in_turn(ctest_t *test) {
    CHECK(test, menu_two_tries() && menu_each_alone());
    CHECK(test, menu_has(menu_seats[0].alone, "Working times", "Bar"));
    CHECK(test, menu_has(menu_seats[1].alone, "My shifts", "Bar"));
    CHECK(test, menu_has(menu_seats[2].alone, "Bar", "Working times"));
    CHECK(test, menu_begin(0) && menu_begin(1) && menu_begin(2));
    for (uint32_t count = 0; count < MENU_STEPS; count++) menu_step(count % MENU_SEATS);
    menu_as_alone(test);
}

static bool menu_both_open(uint32_t steps) {
    if (!menu_two_tries() || !menu_begin(0) || !menu_begin(1)) return false;
    for (uint32_t count = 0; count < steps * 2; count++) menu_step(count % 2);
    return menu_seats[0].step == PAGESERVE_MORE && menu_seats[1].step == PAGESERVE_MORE;
}

static void t_a_keep_between_two_steps_of_an_open_try(ctest_t *test) {
    for (uint32_t steps = 1; steps <= MENU_OPEN_STEPS; steps++) {
        CHECK(test, menu_both_open(steps));
        CHECK(test, page_screens_keep(1));
        CHECK(test, menu_end(1));
        CHECK(test, menu_end(0));
        CHECK(test, menu_has(menu_seats[1].lines, "Working times", "Bar"));
        CHECK(test, menu_has(menu_seats[0].lines, "Working times", "My shifts"));
        CHECK(test, strstr(menu_seats[0].lines, "This try was kept. You see what everybody has now.") != NULL);
        CHECK(test, page_screens_shows("/nights", "page02", "\"label\":\"Bar\""));
    }
}

CTEST_SUITE("page_screens_menu", {"a_try_shows_place_icon_title_and_words_of_the_menu", t_a_try_shows_place_icon_title_and_words_of_the_menu},
            {"a_try_shows_a_page_that_leaves_the_menu", t_a_try_shows_a_page_that_leaves_the_menu},
            {"a_try_shows_a_new_page_in_the_menu", t_a_try_shows_a_new_page_in_the_menu},
            {"a_try_reads_what_its_own_blocks_ask_for", t_a_try_reads_what_its_own_blocks_ask_for},
            {"nobody_else_sees_the_menu_of_a_try", t_nobody_else_sees_the_menu_of_a_try},
            {"a_try_moves_a_page_to_another_address", t_a_try_moves_a_page_to_another_address},
            {"a_try_lights_its_own_entry", t_a_try_lights_its_own_entry},
            {"a_try_opens_no_way_to_a_page_that_is_closed", t_a_try_opens_no_way_to_a_page_that_is_closed},
            {"looks_with_two_tries_and_none_step_in_turn", t_looks_with_two_tries_and_none_step_in_turn},
            {"a_keep_between_two_steps_of_an_open_try", t_a_keep_between_two_steps_of_an_open_try})
