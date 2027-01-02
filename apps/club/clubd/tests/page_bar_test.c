#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/system/clubd_page_system.h"
#include "apps/club/clubd/tests/look_kit.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/reach/face_states.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "systems/posting/system/posting_system.h"

enum { BAR_PLACE_BYTES = 65488, BAR_ARENA_BYTES = 4096, BAR_ARTICLE_BYTES = 40 };

typedef struct bar_read {
    const face_look *look;
    const char *arguments;
    const char *says;
} bar_read;

typedef struct bar_exception {
    const face_look *look;
    const char *reason;
} bar_exception;

static char bar_article[BAR_ARTICLE_BYTES];
static const bar_read bar_reads[] = {{&club_look_calendar_upcoming, "{}", "Velvet Saturday"},
                                     {&club_look_calendar_night, "{\"night\":\"2027-01-17\"}", "Slow Music"},
                                     {&club_look_calendar_line_up_due, "{}", ""},
                                     {&club_look_shifts_mine, "{}", ""},
                                     {&club_look_pos_list_categories, "{}", "Long drinks"},
                                     {&club_look_pos_list_products, "{\"category\":\"10\"}", "Paper Moon"},
                                     {&club_look_pos_product, "{\"product\":\"101\"}", "Paper Moon"},
                                     {&club_look_pos_check_changes, "{}", "Amber Ale"},
                                     {&club_look_pos_waiting_groups, "{}", "Ciders"},
                                     {&club_look_recipes_get, "{\"product\":\"101\"}", "House gin"},
                                     {&club_look_knowhow_list, "{}", "Closing the bar"},
                                     {&club_look_knowhow_get, bar_article, "Wipe the counter."},
                                     {&club_look_posting_not_sent_posts, "{}", ""},
                                     {&club_look_posting_waiting_posts, "{}", ""},
                                     {&club_look_posting_waiting_count, "{}", ""},
                                     {&club_look_posting_planned_posts, "{}", ""},
                                     {&club_look_posting_one_post, "{\"post\":\"00000000000000000000000000000001\"}", ""},
                                     {&club_look_posting_one_yes, "{\"post\":\"00000000000000000000000000000001\"}", ""},
                                     {&club_look_money_night, "{\"night\":\"2027-01-18\"}", ""},
                                     {&club_look_money_night_bar, "{\"night\":\"2027-01-16\"}", ""},
                                     {&club_look_money_night_door, "{\"night\":\"2027-01-16\"}", ""},
                                     {&club_look_money_night_costs, "{\"night\":\"2027-01-16\"}", ""},
                                     {&club_look_money_night_tips, "{\"night\":\"2027-01-16\"}", ""},
                                     {&club_look_money_month, "{\"month\":\"2027-01\"}", ""},
                                     {&club_look_money_month_gaps, "{\"month\":\"2027-01\",\"part\":1}", ""},
                                     {&club_look_money_month_till, "{\"month\":\"2027-01\",\"part\":2}", ""},
                                     {&club_look_money_month_table, "{\"month\":\"2027-01\"}", ""},
                                     {&club_look_money_month_table_head, "{\"month\":\"2027-01\"}", ""},
                                     {&club_look_money_month_table_bills, "{\"month\":\"2027-01\"}", ""},
                                     {&club_look_money_month_table_sugs, "{\"month\":\"2027-01\"}", ""},
                                     {&club_look_bank_card_check, "{\"night\":\"2027-01-16\"}", ""}};
static const bar_exception bar_exceptions[] = {
    {&club_look_posting_key_store, "reads channels.keys, channels.sync, posting.content and editorial.notices through posting_key_look_of"},
    {&club_look_system_now, "reads notify.watch through clubd_page_system_told; shared system_ask also calls outside.status"},
    {&club_look_system_outside, "reads outside.status through clubd_page_system_told; shared system_ask also calls notify.watch"},
    {&club_look_system_requests, "reads root_page_times only; shared system_ask also calls notify.watch and outside.status"},
    {&club_look_system_room, "reads root_page_times only; shared system_ask also calls notify.watch and outside.status"},
    {&club_look_system_slowest, "reads root_page_times only; shared system_ask also calls notify.watch and outside.status"},
    {&club_look_system_tables, "reads root_page_times only; shared system_ask also calls notify.watch and outside.status"},
};
static uint32_t bar_asked;
static uint32_t bar_missing;
static uint32_t bar_extra;
static const char *const *bar_declared;
static uint32_t bar_declared_count;
static face_day_scratch bar_scratch;
static clubd_page_system bar_system;
static timesums bar_sums;
static _Alignas(16) unsigned char bar_place[BAR_PLACE_BYTES];
static _Alignas(16) unsigned char bar_arena[BAR_ARENA_BYTES];
static face_day_answer bar_answer;
static char bar_alone[PAGE_KIT_REPLY_BYTES];
static ev_system bar_posting_copy;
static ev_subsystem bar_posting_subs[EV_MAX_SUBSYSTEMS];
static ev_instance bar_chan_instances[POSTING_CHANNELS_INSTANCES];
static ev_instance bar_ed_instances[POSTING_EDITORIAL_INSTANCES];
static ev_instance bar_shared_instances[POSTING_SHARED_INSTANCES];

static const void *bar_state(void *context, const char *name, size_t bytes) {
    const void *state = clubd_page_state(context, name, bytes);
    uint32_t place = 0;
    while (place < bar_declared_count && strcmp(bar_declared[place], name) != 0) place++;
    bar_asked |= place < bar_declared_count ? UINT32_C(1) << place : 0;
    bar_missing += state == NULL || place == bar_declared_count ? 1 : 0;
    return state;
}

static const void *bar_port_state(void *context, uint16_t system, const char *name, uint32_t *bytes) {
    const root_page_ports *ports = context;
    const void *state = ports->state(ports->context, system, name, bytes);
    uint32_t place = 0;
    while (place < bar_declared_count && strcmp(bar_declared[place], name) != 0) place++;
    if (place < bar_declared_count) bar_asked |= UINT32_C(1) << place;
    else if (strcmp(name, "notify.watch") == 0 || strcmp(name, "outside.status") == 0) bar_extra++;
    else bar_missing++;
    bar_missing += state == NULL ? 1 : 0;
    return state;
}

static root_page_times bar_times(void *context) {
    (void)context;
    return (root_page_times){.sums = &bar_sums, .known = true};
}

static bool bar_club(void) {
    return till_kit_club("PAGE_BLOCKS=on\nICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2\nICASH_CASH_PAY_TYPES=1\n"
                         "ICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n") &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234") &&
           keys_kit_call("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2");
}

static bool bar_goods_ready(void) {
    if (!month_kit_call("supply", "\"action\":\"set_supplier\",\"eik\":\"123456786\",\"name\":\"Invented Drinks\"")) return false;
    if (!month_kit_call("supply", "\"action\":\"set_article\",\"supplier\":\"123456786\",\"code\":\"GIN\",\"name\":\"House gin\",\"unit\":\"ml\","
                                  "\"pack\":700,\"stock\":\"501\"")) return false;
    if (!month_kit_call("supply", "\"action\":\"submit_prices\",\"supplier\":\"123456786\",\"effective\":\"2026-01-01\","
                                  "\"rows\":[{\"code\":\"GIN\",\"net_price\":\"14.70\",\"vat_percent\":20}]")) return false;
    return month_kit_call("money", "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":0,\"door_vat\":0");
}

static bool bar_article_written(void) {
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"")) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    (void)snprintf(bar_article, sizeof bar_article, "{\"article\":\"%u\"}", (unsigned)book->articles[0].article);
    return true;
}

static bool bar_collected(const bar_read *read) {
    face_day_from from = {.context = &clubd_kit_sim.memory.pages.ports, .state = bar_state, .scratch = &bar_scratch};
    face_day_ask ask = {.look = read->look, .rows = 40, .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000,
                        .person = 1, .owner = true, .costs = true, .lead = true};
    core_arena_t arena;
    if (!core_arena_init(&arena, bar_arena, sizeof bar_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(read->arguments), NULL, (json_output_t){&ask.arguments, NULL}) != JSON_OK) return false;
    bar_declared_count = face_states_of(read->look, &bar_declared);
    bar_asked = 0;
    bar_missing = 0;
    bar_answer = (face_day_answer){.place = bar_place, .capacity = sizeof bar_place};
    return face_collect_day(&from, &ask, &bar_answer);
}

static bool bar_holds(const char *words) {
    size_t length = strlen(words);
    for (size_t index = 0; index + length <= bar_answer.bytes; index++) {
        if (memcmp(bar_place + index, words, length) == 0) return true;
    }
    return length == 0;
}

static const bar_read *bar_read_of(const face_look *look) {
    for (size_t index = 0; index < sizeof bar_reads / sizeof bar_reads[0]; index++) {
        if (bar_reads[index].look == look) return &bar_reads[index];
    }
    return NULL;
}

static const bar_exception *bar_exception_of(const face_look *look) {
    for (size_t index = 0; index < sizeof bar_exceptions / sizeof bar_exceptions[0]; index++) {
        if (bar_exceptions[index].look == look) return &bar_exceptions[index];
    }
    return NULL;
}

static bool bar_sound(const bar_read *read) {
    if (read == NULL || !bar_collected(read) || !bar_holds(read->says)) return false;
    return bar_declared_count > 0 && bar_missing == 0 && bar_asked == (UINT32_C(1) << bar_declared_count) - 1;
}

static bool bar_declared_has(const char *name) {
    for (uint32_t place = 0; place < bar_declared_count; place++) {
        if (strcmp(bar_declared[place], name) == 0) return true;
    }
    return false;
}

static void bar_prepare_posting_copy(void) {
    bar_posting_copy = posting_system;
    memcpy(bar_posting_subs, posting_system.subsystems, posting_system.subsystem_count * sizeof bar_posting_subs[0]);
    memcpy(bar_chan_instances, posting_system.subsystems[POSTING_CHANNELS_SLOT - 1].instances, sizeof bar_chan_instances);
    memcpy(bar_ed_instances, posting_system.subsystems[POSTING_EDITORIAL_SLOT - 1].instances, sizeof bar_ed_instances);
    memcpy(bar_shared_instances, posting_system.shared, sizeof bar_shared_instances);
    bar_posting_subs[POSTING_CHANNELS_SLOT - 1].instances = bar_chan_instances;
    bar_posting_subs[POSTING_EDITORIAL_SLOT - 1].instances = bar_ed_instances;
    bar_posting_copy.subsystems = bar_posting_subs;
    bar_posting_copy.shared = bar_shared_instances;
}

static bool bar_key_slot_required(ev_instance *slot, const char *name) {
    void *kept = slot->state;
    posting_key_look look;
    slot->state = NULL;
    bool refused = !posting_key_look_of(&bar_posting_copy, 1u, &look);
    slot->state = kept;
    return refused && bar_declared_has(name);
}

static bool bar_key_store_sound(const face_look *look) {
    static const struct { const char *name; uint32_t where; } slots[] = {
        {"channels.keys", 0}, {"channels.sync", 1}, {"posting.content", 2}, {"editorial.notices", 3}};
    posting_key_look seen;
    bar_declared_count = face_states_of(look, &bar_declared);
    bar_prepare_posting_copy();
    if (!posting_key_look_of(&bar_posting_copy, 1u, &seen) || bar_declared_count != 4) return false;
    ev_instance *targets[] = {&bar_chan_instances[POSTING_CHANNELS_KEYS_AT], &bar_chan_instances[POSTING_CHANNELS_SYNC_AT],
                              &bar_shared_instances[POSTING_SHARED_CONTENT_AT], &bar_ed_instances[POSTING_EDITORIAL_NOTICES_AT]};
    for (size_t index = 0; index < sizeof slots / sizeof slots[0]; index++) {
        if (!bar_key_slot_required(targets[slots[index].where], slots[index].name)) return false;
    }
    return true;
}

static bool bar_system_sound(const face_look *look) {
    root_page_ports spy = {.context = &clubd_kit_sim.memory.pages.ports, .state = bar_port_state, .times = bar_times};
    face_day_ask ask = {.look = look, .rows = 40, .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000, .person = 1, .owner = true};
    bar_declared_count = face_states_of(look, &bar_declared);
    bar_asked = 0;
    bar_missing = 0;
    bar_extra = 0;
    memset(&bar_system, 0, sizeof bar_system);
    memset(&bar_sums, 0, sizeof bar_sums);
    bar_system.plan = clubd_plan_held();
    clubd_page_system_told(&bar_system, &spy, &ask);
    bar_answer = (face_day_answer){.place = bar_place, .capacity = sizeof bar_place};
    uint32_t want = bar_declared_count == 0 ? 0 : (UINT32_C(1) << bar_declared_count) - 1;
    return face_collect_day(&(face_day_from){.context = &spy, .state = bar_state, .scratch = &bar_scratch}, &ask, &bar_answer) &&
           bar_missing == 0 && bar_asked == want && bar_extra == 2 - bar_declared_count;
}

static bool bar_exception_sound(const bar_exception *entry) {
    if (entry == NULL || entry->reason == NULL || entry->reason[0] == '\0') return false;
    if (entry->look == &club_look_posting_key_store) return bar_key_store_sound(entry->look);
    return bar_system_sound(entry->look);
}

__attribute__((noinline)) static bool bar_look_sound(const face_look *look) {
    const bar_read *read = bar_read_of(look);
    return read != NULL ? bar_sound(read) : bar_exception_sound(bar_exception_of(look));
}

__attribute__((noinline)) static void bar_check_block(ctest_t *test, core_str_t name, core_str_t text) {
    screenfile_desk desk;
    core_arena_t room;
    core_arena_t scratch;
    screenfile_glance glance;
    clubd_screens_desk(&desk, &room, &scratch);
    CHECK(test, screenfile_glance_at(&desk, &(screenfile_ask){.name = name, .text = text}, &glance));
    for (uint32_t place = 0; place < glance.look_count; place++) {
        CHECK_EQ_STR(test, bar_look_sound(glance.looks[place]) ? "" : glance.looks[place]->read, "");
    }
}

static void t_every_read_of_every_block_finds_the_states_it_names(ctest_t *test) {
    CHECK(test, bar_club() && bar_article_written() && bar_goods_ready());
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\""));
    core_str_t name = {0};
    core_str_t text = {0};
    for (uint32_t block = 0; clubd_screens_standard_at(SCREENBOOK_BLOCK, block, &name, &text); block++) bar_check_block(test, name, text);
    CHECK(test, clubd_page_state(&clubd_kit_sim.memory.pages.ports, "venue.nothing", 8) == NULL && clubd_page_home("venue.nothing") == 0);
}

static uint16_t bar_system_of_home(uint32_t home) {
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        if (home == UINT32_C(1) << system) return system;
    }
    return EVHOST_NONE;
}

static void t_every_declared_state_has_a_home(ctest_t *test) {
    face_states_row row;
    CHECK(test, bar_club());
    for (uint32_t index = 0; face_states_at(index, &row); index++) {
        for (uint32_t place = 0; place < row.count; place++) {
            uint32_t home = clubd_page_home(row.names[place]);
            uint16_t system = bar_system_of_home(home);
            CHECK_EQ_STR(test, home != 0 ? "" : row.names[place], "");
            CHECK_EQ_STR(test, system != EVHOST_NONE && evhost_selector(&clubd_kit_sim.memory.host, system, row.names[place]) != EVHOST_NONE
                                   ? "" : row.names[place], "");
        }
    }
    CHECK(test, clubd_page_home("editorial.posts") != 0 && clubd_page_home("editorial.posts") == clubd_page_home("posting.content"));
}

static void t_a_page_counts_the_systems_its_blocks_read(ctest_t *test) {
    static const char *const live[] = {"nights", "shifts", "menu"};
    const clubd_try none = {0};
    const uint32_t venue = UINT32_C(1) << CLUB_VENUE;
    const uint32_t menu = venue | UINT32_C(1) << CLUB_MONEY;
    for (size_t index = 0; index < sizeof live / sizeof live[0]; index++) CHECK_EQ_U64(test, clubd_plan_homes(live[index]), venue);
    CHECK_EQ_U64(test, clubd_plan_homes("tonight"), venue | UINT32_C(1) << CLUB_HOUSE | UINT32_C(1) << CLUB_POSTING);
    CHECK_EQ_U64(test, clubd_plan_homes("night"), menu | UINT32_C(1) << CLUB_TRADE);
    CHECK_EQ_U64(test, clubd_plan_homes("bar"), menu);
    CHECK_EQ_U64(test, clubd_plan_homes("group"), menu);
    CHECK_EQ_U64(test, clubd_plan_homes("product"), menu | UINT32_C(1) << CLUB_TRADE);
    CHECK_EQ_U64(test, clubd_plan_homes("knowhow"), venue | UINT32_C(1) << CLUB_HOUSE);
    CHECK_EQ_U64(test, clubd_plan_homes("article"), venue | UINT32_C(1) << CLUB_HOUSE);
    CHECK_EQ_U64(test, clubd_plan_homes("system"), venue | UINT32_C(1) << CLUB_FRONT | UINT32_C(1) << CLUB_OUTSIDE);
    CHECK_EQ_U64(test, clubd_plan_homes_at(core_str_from_cstr("/night/2027-01-17"), &none, NULL), menu | UINT32_C(1) << CLUB_TRADE);
    CHECK_EQ_U64(test, clubd_plan_homes_at(core_str_from_cstr("/no/such/page"), &none, NULL), venue);
    clubd_plan_off_set(UINT64_C(1) << CLUBD_PLAN_SYSTEM_ON);
    CHECK_EQ_U64(test, clubd_plan_sources_at_in(clubd_plan_held(), core_str_from_cstr("/system"), &none, NULL).outside, CLUBD_PLAN_OUTSIDE_SYSTEM);
    CHECK_EQ_U64(test, clubd_plan_sources_at_in(clubd_plan_held(), core_str_from_cstr("/"), &none, NULL).outside, CLUBD_PLAN_OUTSIDE_KEYS);
    CHECK_EQ_U64(test, clubd_plan_sources_at_in(clubd_plan_held(), core_str_from_cstr("/posts"), &none, NULL).outside, CLUBD_PLAN_OUTSIDE_KEYS);
    CHECK_EQ_U64(test, clubd_plan_sources_at_in(clubd_plan_held(), core_str_from_cstr("/bar"), &none, NULL).outside, 0);
}

static uint64_t bar_store(const char *page) {
    return clubd_page_store(&clubd_kit_sim.memory.pages.ports, clubd_plan_homes(page));
}

static uint64_t bar_events(uint16_t system) {
    return evhost_next_seq(&clubd_kit_sim.memory.host, system);
}

static void t_a_change_moves_the_number_of_the_pages_that_read_it(ctest_t *test) {
    CHECK(test, bar_club());
    uint64_t bar = bar_store("bar");
    uint64_t product = bar_store("product");
    uint64_t live = bar_store("tonight");
    uint64_t night = bar_store("night");
    uint64_t money = bar_events(CLUB_MONEY);
    uint64_t trade = bar_events(CLUB_TRADE);
    uint64_t venue = bar_events(CLUB_VENUE);
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\",\"order\":3"));
    CHECK(test, keys_kit_call("caller01", "recipes", "\"action\":\"set\",\"product\":\"104\",\"components\":[{\"stock\":\"501\",\"amount\":20}]"));
    money = bar_events(CLUB_MONEY) - money;
    trade = bar_events(CLUB_TRADE) - trade;
    venue = bar_events(CLUB_VENUE) - venue;
    CHECK(test, money > 0 && trade > 0);
    CHECK_EQ_U64(test, bar_store("tonight") - live, venue);
    CHECK_EQ_U64(test, bar_store("night") - night, venue + money + trade);
    CHECK_EQ_U64(test, bar_store("bar") - bar, venue + money);
    CHECK_EQ_U64(test, bar_store("product") - product, venue + money + trade);
}

static bool bar_look_done(const char *address, uint32_t steps) {
    bool more = clubd_look_kit_begin(0, address, 1);
    if (!more) return false;
    for (uint32_t count = 0; more; count++) {
        if (count == steps && !keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":777")) return false;
        more = look_kit_step(0);
    }
    return look_kit_finish(0);
}

static void bar_check_alone(ctest_t *test, const char *address, uint32_t steps, uint32_t reads) {
    uint64_t venue = bar_events(CLUB_VENUE);
    uint64_t money = bar_events(CLUB_MONEY);
    uint32_t before = clubd_blocks_reads();
    CHECK(test, bar_look_done(address, steps));
    CHECK_EQ_U64(test, clubd_blocks_reads() - before, reads);
    CHECK_EQ_U64(test, bar_events(CLUB_VENUE), venue);
    CHECK(test, bar_events(CLUB_MONEY) > money);
    CHECK_EQ_STR(test, clubd_look_kit_lines(0), bar_alone);
}

static void t_a_change_of_the_menu_leaves_the_live_pages_alone(ctest_t *test) {
    static const char *const addresses[] = {"/", "/nights", "/shifts", "/menu"};
    CHECK(test, bar_club());
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        uint32_t before = clubd_blocks_reads();
        CHECK(test, bar_look_done(addresses[index], LOOK_KIT_STEPS));
        uint32_t alone = clubd_blocks_reads() - before;
        memcpy(bar_alone, clubd_look_kit_lines(0), sizeof bar_alone);
        uint32_t all = look_kit_steps(0);
        CHECK(test, all > 1);
        for (uint32_t steps = 1; steps < all; steps++) bar_check_alone(test, addresses[index], steps, alone);
    }
}

CTEST_SUITE("clubd_page_bar", {"every_read_of_every_block_finds_the_states_it_names", t_every_read_of_every_block_finds_the_states_it_names},
            {"every_declared_state_has_a_home", t_every_declared_state_has_a_home},
            {"a_page_counts_the_systems_its_blocks_read", t_a_page_counts_the_systems_its_blocks_read},
            {"a_change_moves_the_number_of_the_pages_that_read_it", t_a_change_moves_the_number_of_the_pages_that_read_it},
            {"a_change_of_the_menu_leaves_the_live_pages_alone", t_a_change_of_the_menu_leaves_the_live_pages_alone})
