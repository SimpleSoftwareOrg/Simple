#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/page_keys/clubd_page_keys.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_store.h"
#include "apps/club/clubd/system/clubd_page_system.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { WATCH_PAGES = 18, WATCH_ADDRESS_BYTES = 96, WATCH_ARGS_BYTES = 256, WATCH_STEPS = 256, WATCH_SYNC_MS = 30000 };

typedef bool (*watch_mutate_fn)(void);

typedef struct watch_event {
    uint16_t system;
    watch_mutate_fn run;
} watch_event;

typedef struct watch_case {
    const char *page;
    const char *address;
    bool uses_article;
    bool uses_post;
    uint32_t tested_homes;
    watch_mutate_fn unrelated;
} watch_case;

static const char WATCH_MORE[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char *const WATCH_NIGHTS_A[] = {
    "Masks and Mirrors", "Velvet Saturday", "Slow Music", "Paper Lanterns", "The Quiet Room", "Winter Garden", "Red Thread"};
static const char *const WATCH_NIGHTS_B[] = {
    "Masks Renamed", "Velvet Renamed", "Slow Renamed", "Paper Lanterns", "The Quiet Room", "Winter Garden", "Red Thread"};

static uint32_t watch_article;
static int64_t watch_now;
static uint32_t watch_step_seq;
static uint32_t watch_nights_turn;
static clubd_page_system watch_system;
static char watch_before[PAGE_KIT_REPLY_BYTES];
static char watch_after[PAGE_KIT_REPLY_BYTES];
static char watch_address_room[WATCH_ADDRESS_BYTES];
static char watch_args[WATCH_ARGS_BYTES];
static timesums watch_sums;
static root_page_times watch_fake_times;
static bool watch_store_on;
static bool (*watch_saved_serves)(void *context, core_str_t name);
static root_page_times (*watch_saved_times)(void *context);

static bool watch_unrelated_pos(void) {
    watch_step_seq++;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":%u", 500u + watch_step_seq);
    return keys_kit_call("caller01", "pos", watch_args);
}

static bool watch_unrelated_money_tick(void) {
    uint64_t before = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY);
    clock_tick tick = {.at_s = (uint32_t)watch_now, .asked_s = (uint32_t)watch_now};
    evhost_input input = {.system = CLUB_MONEY, .kind = MONEY_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_ran ran = {0};
    return evhost_push(&clubd_kit_sim.memory.host, &input) == EVHOST_OK &&
           evhost_run(&clubd_kit_sim.memory.host, &ran) == EVHOST_OK &&
           evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY) > before;
}

static bool watch_change_shift(void) {
    return keys_kit_call("caller01", "shifts", "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"position\":\"Bar\",\"person\":1");
}

static bool watch_change_money(void) {
    watch_step_seq++;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"update_product\",\"product_id\":\"101\",\"price_cents\":%u", 700u + watch_step_seq);
    if (!keys_kit_call("caller01", "pos", watch_args)) return false;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"add_product\",\"name\":\"Drink %u\",\"category\":\"10\",\"price_cents\":600",
                   (unsigned)watch_step_seq);
    if (!keys_kit_call("caller01", "pos", watch_args)) return false;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":%u,\"door\":0", 12000u + watch_step_seq);
    return month_kit_call("money", watch_args);
}

static bool watch_change_gaps(void) {
    return month_kit_call("money", "\"action\":\"add_cost_line\",\"name\":\"Power\",\"how\":\"per_month\",\"confirm\":true,\"seen\":0");
}

static bool watch_change_trade(void) {
    watch_step_seq++;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":%u}]",
                   50u + watch_step_seq);
    return keys_kit_call("caller01", "recipes", watch_args);
}

static bool watch_change_house(void) {
    watch_step_seq++;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"create\",\"title\":\"Note %u\",\"body\":\"Body %u.\"",
                   (unsigned)watch_step_seq, (unsigned)watch_step_seq);
    if (!keys_kit_call("caller01", "knowhow", watch_args)) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count == 0) return false;
    uint32_t latest = book->articles[book->count - 1u].article;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u", (unsigned)latest);
    return keys_kit_call("caller01", "knowhow", watch_args);
}

static bool watch_change_article(void) {
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"read\",\"article\":%u,\"version\":1", (unsigned)watch_article);
    return keys_kit_call("caller01", "knowhow", watch_args);
}

static bool watch_read_hex(const char *mark, char *into, size_t digits) {
    const char *place = strstr(keys_kit_reply, mark);
    size_t skip = strlen(mark);
    if (place == NULL || strspn(place + skip, "0123456789abcdef") < digits) return false;
    memcpy(into, place + skip, digits);
    into[digits] = '\0';
    return true;
}

static bool watch_change_posting(void) {
    char post_id[POSTS_KIT_DIGITS + 1];
    watch_step_seq++;
    (void)snprintf(watch_args, sizeof watch_args,
                   "\"action\":\"compose\",\"key\":\"watch-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Watch %u.\"",
                   (unsigned)watch_step_seq, (long long)(watch_now + 3 * 86400), (unsigned)watch_step_seq);
    if (!keys_kit_call("caller01", "posting", watch_args) || !watch_read_hex("post: ", post_id, POSTS_KIT_DIGITS)) return false;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Edited %u.\"",
                   posts_kit_numbers[POSTS_KIT_WAITING], (unsigned)watch_step_seq);
    return keys_kit_call("caller01", "posting", watch_args);
}

static bool watch_change_outside(void) {
    watch_nights_turn ^= 1u;
    keys_kit_sent.nights = watch_nights_turn != 0 ? WATCH_NIGHTS_B : WATCH_NIGHTS_A;
    keys_kit_sent.events = 7;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, WATCH_SYNC_MS) == HOSTSIM_RUNNING;
}

static const watch_event watch_events[] = {
    {CLUB_VENUE, watch_change_outside},
    {CLUB_MONEY, watch_change_money},
    {CLUB_TRADE, watch_change_trade},
    {CLUB_HOUSE, watch_change_house},
    {CLUB_POSTING, watch_change_posting},
    {CLUB_OUTSIDE, watch_change_outside},
};

static const watch_case watch_cases[WATCH_PAGES] = {
    {"tonight", "/", false, false, UINT32_C(1) << CLUB_VENUE | UINT32_C(1) << CLUB_HOUSE | UINT32_C(1) << CLUB_POSTING, watch_unrelated_pos},
    {"nights", "/nights", false, false, UINT32_C(1) << CLUB_VENUE, watch_unrelated_pos},
    {"night", "/night/2027-01-13", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"shifts", "/shifts", false, false, UINT32_C(1) << CLUB_VENUE, watch_unrelated_pos},
    {"bar", "/bar", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"group", "/bar/group/10", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"product", "/bar/101", false, false, UINT32_C(1) << CLUB_TRADE, watch_change_house},
    {"knowhow", "/knowhow", false, false, UINT32_C(1) << CLUB_HOUSE, watch_unrelated_pos},
    {"article", NULL, true, false, UINT32_C(1) << CLUB_HOUSE, watch_unrelated_pos},
    {"posts", "/posts", false, false, UINT32_C(1) << CLUB_POSTING, watch_unrelated_pos},
    {"post", NULL, false, true, UINT32_C(1) << CLUB_POSTING, watch_unrelated_pos},
    {"menu", "/menu", false, false, 0, watch_unrelated_pos},
    {"money", "/money", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"money_month", "/money/2027-01", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"money_gaps", "/money/2027-01/gaps", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"money_night", "/night/2027-01-13/money", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"sold_night", "/night/2027-01-13/sold", false, false, UINT32_C(1) << CLUB_MONEY, watch_change_house},
    {"system", "/system", false, false, UINT32_C(1) << CLUB_OUTSIDE, watch_unrelated_money_tick},
};

static bool watch_store_fill(void) {
    static const char *const names[MADE_ENTRIES] = {"telegram-bot-token-test", "telegram-bot-token", "telegram-staff-bot-token"};
    made_store_init(&store_kit_made, &clubd_kit_sim.clock);
    for (uint32_t index = 0; index < MADE_ENTRIES; index++) {
        store_kit_made.entries[index] = (made_entry){.path = names[index], .value = keys_kit_first, .version = 1, .there = true};
    }
    return true;
}

static bool watch_make_post(uint32_t index) {
    (void)snprintf(watch_args, sizeof watch_args,
                   "\"action\":\"compose\",\"key\":\"seed-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Seed %u.\"",
                   (unsigned)index, (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + (long long)(index + 3u) * 86400), (unsigned)index);
    return keys_kit_call("caller01", "posting", watch_args) && watch_read_hex("post: ", posts_kit_numbers[index], POSTS_KIT_DIGITS);
}

static bool watch_club_seed(void) {
    if (!keys_kit_channel_ready()) return false;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                                                 "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1")) return false;
    if (!watch_make_post(POSTS_KIT_WAITING) || !store_kit_settle()) return false;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Wipe.\"")) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    watch_article = book->articles[0].article;
    (void)snprintf(watch_args, sizeof watch_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u", (unsigned)watch_article);
    if (!keys_kit_call("caller01", "knowhow", watch_args)) return false;
    return keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\",\"order\":3");
}

static bool watch_club(void) {
    static char lines[1024];
    const char *const parts[] = {WATCH_MORE, "KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE=", made_role,
                                 "\nKEYSTORE_SECRET=", made_secret, "\n", keys_kit_lines};
    core_buf_t buf;
    watch_step_seq = 0;
    watch_nights_turn = 0;
    if (!core_buf_init(&buf, lines, sizeof lines)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&buf, core_str_from_cstr(parts[index]));
    if (core_buf_overflow(&buf) || !watch_store_fill()) return false;
    keys_kit_local = &made_sys;
    keys_kit_local_context = &store_kit_made;
    bool ready = till_kit_club(lines);
    keys_kit_local = NULL;
    keys_kit_local_context = NULL;
    if (!ready || !watch_club_seed()) return false;
    watch_now = hostsim_wall_ms(&clubd_kit_sim) / 1000;
    return true;
}

static const char *watch_address_of(const watch_case *entry) {
    if (entry->uses_article) {
        (void)snprintf(watch_address_room, sizeof watch_address_room, "/knowhow/%u", (unsigned)watch_article);
        return watch_address_room;
    }
    if (entry->uses_post) {
        (void)snprintf(watch_address_room, sizeof watch_address_room, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
        return watch_address_room;
    }
    return entry->address;
}

static uint64_t watch_store_of(const char *address, uint32_t person) {
    const root_page_ports *ports = &clubd_kit_sim.memory.pages.ports;
    const screenbook_book *book = clubd_page_state(ports, screenbook_state_name, sizeof(screenbook_book));
    const clubd_try none = {0};
    if (!clubd_plan_fresh(book)) return UINT64_MAX;
    const clubd_plan_sources sources = clubd_plan_sources_at_in(clubd_plan_held(), core_str_from_cstr(address), &none, NULL);
    bool owner = clubd_page_is_owner(ports, person);
    uint64_t extra = 0;
    if (owner && (sources.outside & CLUBD_PLAN_OUTSIDE_SYSTEM) != 0) extra += clubd_page_system_mark(&watch_system, ports, watch_now);
    if (owner && (sources.outside & CLUBD_PLAN_OUTSIDE_KEYS) != 0) {
        const keycard_ask keys = clubd_page_keys_of(ports, NULL, 0);
        extra += clubd_page_store_mark(&keys);
    }
    return clubd_page_store(ports, sources.homes) + clubd_plan_changes(clubd_plan_held()) + extra;
}

static bool watch_draw(const char *address, uint32_t person, char out[PAGE_KIT_REPLY_BYTES]) {
    static const char *const emails[] = {"", "caller01@example.org", "caller02@example.org"};
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    pageserve_ask ask = {.address = core_str_from_cstr(address), .email = core_str_from_cstr(emails[person]),
                         .person = {.number = person, .standing = PAGESERVE_KNOWN}, .wide = 412, .line = 38, .now_utc = watch_now};
    core_buf_t lines;
    pageserve_step step = PAGESERVE_MORE;
    memset(out, 0, PAGE_KIT_REPLY_BYTES);
    if (!core_buf_init(&lines, out, PAGE_KIT_REPLY_BYTES - 1u)) return false;
    asks->ops->turn_to(asks->context, 0);
    if (!asks->ops->begin(asks->context, &ask)) return false;
    for (uint32_t count = 0; count < WATCH_STEPS && step == PAGESERVE_MORE; count++) step = asks->ops->step(asks->context, &lines);
    return step == PAGESERVE_DONE;
}

static bool watch_serves_fake(void *context, core_str_t name) {
    (void)context;
    (void)name;
    return watch_store_on;
}

static root_page_times watch_times_fake(void *context) {
    (void)context;
    return watch_fake_times;
}

static bool watch_check_case_event(const char *address, const watch_event *event) {
    uint64_t before = watch_store_of(address, 1);
    if (!watch_draw(address, 1, watch_before)) return false;
    if (!event->run()) return false;
    uint64_t after = watch_store_of(address, 1);
    if (!watch_draw(address, 1, watch_after)) return false;
    return after != before && strcmp(watch_before, watch_after) != 0;
}

static bool watch_check_unrelated(const char *address, watch_mutate_fn run) {
    uint64_t before = watch_store_of(address, 1);
    if (!watch_draw(address, 1, watch_before)) return false;
    if (!run()) return false;
    uint64_t after = watch_store_of(address, 1);
    if (!watch_draw(address, 1, watch_after)) return false;
    return after == before && strcmp(watch_before, watch_after) == 0;
}

static watch_event watch_event_for(const watch_case *entry, watch_event event) {
    if (entry->uses_article && event.system == CLUB_HOUSE) event.run = watch_change_article;
    if (strcmp(entry->page, "shifts") == 0 && event.system == CLUB_VENUE) event.run = watch_change_shift;
    if (strcmp(entry->page, "money_gaps") == 0 && event.system == CLUB_MONEY) event.run = watch_change_gaps;
    return event;
}

static bool watch_check_one(ctest_t *test, const watch_case *entry) {
    const char *address = watch_address_of(entry);
    uint32_t homes = clubd_plan_homes(entry->page);
    if (!watch_check_unrelated(address, entry->unrelated)) {
        CHECK_EQ_STR(test, entry->page, "unrelated");
        return false;
    }
    for (size_t index = 0; index < sizeof watch_events / sizeof watch_events[0]; index++) {
        uint32_t bit = UINT32_C(1) << watch_events[index].system;
        if ((homes & bit) == 0 || (entry->tested_homes & bit) == 0) continue;
        watch_event event = watch_event_for(entry, watch_events[index]);
        if (!watch_check_case_event(address, &event)) {
            CHECK_EQ_STR(test, entry->page, "event");
            return false;
        }
    }
    return true;
}

static void t_every_standard_page_is_in_the_watch_table(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t count = 0;
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
        bool found = false;
        char missing[WATCH_ADDRESS_BYTES];
        size_t copy = name.len < sizeof missing - 1u ? name.len : sizeof missing - 1u;
        memcpy(missing, name.ptr, copy);
        missing[copy] = '\0';
        for (size_t row = 0; row < WATCH_PAGES; row++) found = found || core_str_eq(name, core_str_from_cstr(watch_cases[row].page));
        CHECK_EQ_STR(test, found ? "" : missing, "");
        count++;
    }
    CHECK_EQ_U64(test, count, WATCH_PAGES);
}

static void t_each_page_moves_for_watched_events_and_ignores_others(ctest_t *test) {
    CHECK(test, watch_club());
    for (size_t index = 0; index < WATCH_PAGES; index++) {
        CHECK(test, watch_check_one(test, &watch_cases[index]));
    }
}

static void watch_check_key_flip(ctest_t *test, const char *address) {
    watch_store_on = true;
    uint64_t owner_before = watch_store_of(address, 1);
    uint64_t staff_before = watch_store_of(address, 2);
    CHECK(test, watch_draw(address, 1, watch_before));
    watch_store_on = false;
    CHECK(test, watch_store_of(address, 1) != owner_before);
    CHECK_EQ_U64(test, watch_store_of(address, 2), staff_before);
    CHECK(test, watch_draw(address, 1, watch_after) && strcmp(watch_before, watch_after) != 0);
}

static void t_non_event_changes_move_store_and_rows(ctest_t *test) {
    root_page_ports *ports = &clubd_kit_sim.memory.pages.ports;
    CHECK(test, watch_club());
    watch_saved_serves = ports->store_serves;
    watch_saved_times = ports->times;
    ports->store_serves = watch_serves_fake;
    ports->times = watch_times_fake;
    watch_store_on = true;
    memset(&watch_sums, 0, sizeof watch_sums);
    watch_fake_times = (root_page_times){.sums = &watch_sums, .known = true};
    watch_check_key_flip(test, "/posts");
    uint64_t nights_before = watch_store_of("/nights", 1);
    uint64_t system_before = watch_store_of("/system", 1);
    CHECK(test, watch_draw("/system", 1, watch_before));
    watch_fake_times.days_unread = 1;
    CHECK(test, watch_store_of("/system", 1) != system_before);
    CHECK_EQ_U64(test, watch_store_of("/nights", 1), nights_before);
    CHECK(test, watch_draw("/system", 1, watch_after) && strcmp(watch_before, watch_after) != 0);
    ports->store_serves = watch_saved_serves;
    ports->times = watch_saved_times;
}

CTEST_SUITE("clubd_page_watch",
            {"every_standard_page_is_in_the_watch_table", t_every_standard_page_is_in_the_watch_table},
            {"each_page_moves_for_watched_events_and_ignores_others", t_each_page_moves_for_watched_events_and_ignores_others},
            {"non_event_changes_move_store_and_rows", t_non_event_changes_move_store_and_rows})
