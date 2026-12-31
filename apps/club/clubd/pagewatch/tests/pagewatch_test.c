#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/people/people/people.h"

enum {
    TEST_PAGES = 17, TEST_ARGS_BYTES = 256, TEST_OWNER_PERSON = 1, TEST_STAFF_PERSON = 2,
    TEST_OFF_POSTS = 1u << 4, TEST_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON,
    TEST_DAY_BEFORE_S = 1800075540, TEST_DAY_AFTER_S = 1800075600,
    TEST_DST_SPRING_BEFORE_S = 1806206340, TEST_DST_SPRING_AFTER_S = 1806206400,
    TEST_DST_FALL_BEFORE_S = 1824958740, TEST_DST_FALL_AFTER_S = 1824958800,
    TEST_HALF_MINUTE_S = 30, TEST_FULL_MINUTE_S = 60,
    TEST_SWAP_KINDS = 1280, TEST_SWAP_REFS = 3072, TEST_SWAP_INSTANCES = 320, TEST_SWAP_ARENA_BYTES = 16777216
};

static const char TEST_MORE[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";

static clubd_pagewatch test_watch;
static evfollow test_follower;
static _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char test_follow_buf[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
static int64_t test_now;
static uint32_t test_seq;
static char test_args[TEST_ARGS_BYTES];
static keycard_ask test_keys;
static bool test_have_keys;
static timesums test_sums;
static root_page_times test_fake_times;
static people_owners test_fake_owners;
static bool test_override_owners;
static bool test_override_times;
static const void *(*test_saved_state)(void *context, uint16_t system, const char *name, uint32_t *bytes);
static root_page_times (*test_saved_times)(void *context);
static evplan_kind test_swap_kinds[TEST_SWAP_KINDS]; static evplan_ref test_swap_refs[TEST_SWAP_REFS];
static evplan_instance test_swap_instances[TEST_SWAP_INSTANCES]; static ev_system test_swap_system;
static ev_subsystem test_swap_subsystems[EV_MAX_SUBSYSTEMS]; static ev_module test_swap_module;
static ev_selector test_swap_selectors[EV_MAX_SELECTORS]; static const ev_system *test_swap_systems[CLUB_SYSTEMS];
static ev_application test_swap_application;

static clubd_pagewatch_world test_world(int64_t now_utc, uint64_t off_bits, uint64_t press_bits) {
    return (clubd_pagewatch_world){.host = &clubd_kit_sim.memory.host, .follower = &test_follower, .plan = clubd_plan_held(),
                                   .ports = &clubd_kit_sim.memory.pages.ports, .keys = &test_keys,
                                   .now_utc = now_utc, .off_bits = off_bits, .press_bits = press_bits, .has_keys = test_have_keys};
}

static clubd_pagewatch_ask test_ask(uint32_t person, const char *address, uint64_t since, int64_t now_utc) {
    return (clubd_pagewatch_ask){.host = &clubd_kit_sim.memory.host, .ports = &clubd_kit_sim.memory.pages.ports,
                                 .address = core_str_from_cstr(address), .since = since, .now_utc = now_utc,
                                 .person = person, .by_minute = true};
}

static bool test_open_follow(void) {
    const evfollow_args args = {.files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), .name = core_str_from_cstr("events.raw"),
                                .buffer = test_follow_buf, .buffer_bytes = sizeof test_follow_buf};
    return evfollow_open(&test_follower, &args) == EVFOLLOW_OK;
}
static bool test_club(void) {
    test_seq = 0; test_have_keys = true; test_override_owners = false; test_override_times = false;
    test_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60, .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!till_kit_club(TEST_MORE) || !test_open_follow()) return false;
    test_now = TEST_DAY_BEFORE_S - TEST_FULL_MINUTE_S * 2;
    const clubd_pagewatch_world world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    return clubd_pagewatch_init(&test_watch, &world);
}

static bool test_push_clock_tick(void) {
    uint64_t before = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY);
    clock_tick tick = {.at_s = (uint32_t)test_now, .asked_s = (uint32_t)test_now};
    evhost_input input = {.system = CLUB_MONEY, .kind = MONEY_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_ran ran = {0};
    return evhost_push(&clubd_kit_sim.memory.host, &input) == EVHOST_OK &&
           evhost_run(&clubd_kit_sim.memory.host, &ran) == EVHOST_OK &&
           evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY) > before;
}

static const void *test_state_spy(void *context, uint16_t system, const char *name, uint32_t *bytes) {
    if (test_override_owners && strcmp(name, "people.owners") == 0) {
        if (bytes != NULL) *bytes = sizeof test_fake_owners;
        return &test_fake_owners;
    }
    return test_saved_state(context, system, name, bytes);
}

static root_page_times test_times_spy(void *context) {
    if (test_override_times) return test_fake_times;
    return test_saved_times(context);
}

static void check_page_time_flag(ctest_t *test, const char *address, bool wants_minute) {
    uint16_t page = 0;
    uint8_t flags;
    CHECK(test, clubd_pagewatch_page_index(&test_watch, core_str_from_cstr(address), &page));
    flags = clubd_pagewatch_page_flags(&test_watch, page);
    CHECK_EQ_U64(test, (flags & CLUBD_PAGEWATCH_TIME_MINUTE) != 0, wants_minute);
}

static void t_tables_derived_and_room_fits(ctest_t *test) {
    static const char *const minute_pages[] = {"/", "/system", "/nights", "/night/2027-01-13", "/shifts", "/bar", "/bar/group/10",
                                               "/bar/101", "/knowhow", "/knowhow/1", "/posts",
                                               "/posts/00000000000000000000000000000001", "/menu", "/money",
                                               "/money/2027-01", "/night/2027-01-13/money", "/night/2027-01-13/sold"};
    clubd_pagewatch_counts counts;
    CHECK(test, test_club());
    counts = clubd_pagewatch_get_counts(&test_watch);
    fprintf(stderr, "pagewatch: sizeof=%zu systems=%u kinds=%u selectors=%u kind_refs=%u pages=%u\n",
            sizeof test_watch, counts.systems, counts.kinds, counts.selectors, counts.kind_refs, counts.pages);
    CHECK_EQ_U64(test, counts.systems, CLUB_SYSTEMS);
    CHECK_EQ_U64(test, counts.kinds, CLUB_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.pages, TEST_PAGES);
    CHECK(test, counts.selectors > 0 && counts.selectors < CLUBD_PAGEWATCH_SELECTORS_MAX);
    CHECK(test, counts.kind_refs > 0 && counts.kind_refs < CLUBD_PAGEWATCH_KIND_REFS_MAX);
    for (uint16_t page = 0; page < counts.pages; page++) {
        CHECK_EQ_U64(test, clubd_pagewatch_page_flags(&test_watch, page) & CLUBD_PAGEWATCH_UNSURE, 0);
    }
    for (size_t index = 0; index < sizeof minute_pages / sizeof minute_pages[0]; index++) check_page_time_flag(test, minute_pages[index], true);
}

static void t_idle_and_layout_ignored(ctest_t *test) {
    uint64_t since; clubd_pagewatch_ask ask;
    CHECK(test, test_club()); since = clubd_pagewatch_now(&test_watch); CHECK(test, since != 0);
    ask = test_ask(TEST_OWNER_PERSON, "/bar/101", since, test_now);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.address = core_str_from_cstr("/bar/101?wide=412&line=38"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.address = core_str_from_cstr("/bar/101?wide=1440&line=60&charts=1&ground=1&emoji=1");
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.address = core_str_from_cstr("/bar/104?retry=1"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.address = core_str_from_cstr("/bar/101?try=1"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.address = core_str_from_cstr("/bar/101?wide=412&try=5"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.address = core_str_from_cstr("/no/such/page"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_GONE);
    ask.address = core_str_from_cstr("/night/not-a-day"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_GONE);
    ask.address = core_str_from_cstr("/money/not-a-month"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_GONE);
}

typedef struct test_expect {
    uint32_t person;
    const char *address;
    clubd_pagewatch_verdict wanted;
} test_expect;

static void check_verdict(ctest_t *test, const test_expect *expect, uint64_t since) {
    clubd_pagewatch_ask ask = test_ask(expect->person, expect->address, since, test_now);
    clubd_pagewatch_verdict got = clubd_pagewatch_state(&test_watch, &ask);
    if (got != expect->wanted) {
        fprintf(stderr, "verdict mismatch %s: got=%s wanted=%s\n",
                expect->address, clubd_pagewatch_verdict_name(got), clubd_pagewatch_verdict_name(expect->wanted));
    }
    CHECK_EQ_U64(test, got, expect->wanted);
}

static void check_owner_list(ctest_t *test, const char *const *pages, uint64_t since, clubd_pagewatch_verdict wanted) {
    for (size_t index = 0; pages[index] != NULL; index++) {
        const test_expect expect = {TEST_OWNER_PERSON, pages[index], wanted};
        check_verdict(test, &expect, since);
    }
}

static void test_setup_fake_times(void) {
    root_page_ports *ports = &clubd_kit_sim.memory.pages.ports;
    test_saved_times = ports->times;
    ports->times = test_times_spy;
    memset(&test_sums, 0, sizeof test_sums);
    test_fake_times = (root_page_times){.sums = &test_sums, .known = true};
    test_override_times = true;
}

static void test_restore_times(void) {
    test_override_times = false;
    clubd_kit_sim.memory.pages.ports.times = test_saved_times;
}

static void t_clock_and_pos_selectors(ctest_t *test) {
    static const char *const pos_hit[] = {"/bar", "/bar/group/10", "/bar/101", NULL};
    static const char *const pos_miss[] = {"/nights", "/shifts", "/menu", "/knowhow", NULL};
    clubd_pagewatch_world world; uint64_t since;
    CHECK(test, test_club()); test_setup_fake_times();
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    since = clubd_pagewatch_now(&test_watch);
    CHECK(test, test_push_clock_tick());
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/system", CLUBD_PAGEWATCH_CHANGED}, since);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/system", CLUBD_PAGEWATCH_SAME}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
    test_seq++;
    (void)snprintf(test_args, sizeof test_args, "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":%u", 500u + test_seq);
    CHECK(test, keys_kit_call("caller01", "pos", test_args));
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_owner_list(test, pos_hit, since, CLUBD_PAGEWATCH_CHANGED); check_owner_list(test, pos_miss, since, CLUBD_PAGEWATCH_SAME);
    test_restore_times();
}

static void t_recipe_and_knowhow_selectors(ctest_t *test) {
    static const char *const rec_hit[] = {"/bar/101", "/money/2027-01", NULL};
    static const char *const rec_miss[] = {"/night/2027-01-13", "/bar", "/nights", NULL};
    static const char *const know_hit[] = {"/knowhow", "/", NULL};
    static const char *const know_miss[] = {"/bar", "/nights", NULL};
    clubd_pagewatch_world world; uint64_t since;
    CHECK(test, test_club()); world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0); since = clubd_pagewatch_now(&test_watch);
    CHECK(test, keys_kit_call("caller01", "recipes", "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":55}]"));
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_owner_list(test, rec_hit, since, CLUBD_PAGEWATCH_CHANGED); check_owner_list(test, rec_miss, since, CLUBD_PAGEWATCH_SAME);
    since = clubd_pagewatch_now(&test_watch);
    CHECK(test, keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Check\",\"body\":\"Clean.\""));
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_owner_list(test, know_hit, since, CLUBD_PAGEWATCH_CHANGED); check_owner_list(test, know_miss, since, CLUBD_PAGEWATCH_SAME);
}

static void t_rights_taken_away(ctest_t *test) {
    clubd_pagewatch_world world;
    clubd_pagewatch_ask viewer_ask;
    uint64_t since;
    CHECK(test, test_club());
    since = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_STAFF_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
    check_verdict(test, &(test_expect){TEST_STAFF_PERSON, "/money", CLUBD_PAGEWATCH_GONE}, since);
    check_verdict(test, &(test_expect){0, "/bar", CLUBD_PAGEWATCH_GONE}, since);
    viewer_ask = test_ask(0, "/system", since, test_now);
    viewer_ask.viewer = true;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &viewer_ask), CLUBD_PAGEWATCH_GONE);
    viewer_ask.address = core_str_from_cstr("/bar");
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &viewer_ask), CLUBD_PAGEWATCH_SAME);
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    check_verdict(test, &(test_expect){TEST_STAFF_PERSON, "/bar", CLUBD_PAGEWATCH_GONE}, since);
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_STAFF_PERSON, "/bar", CLUBD_PAGEWATCH_GONE}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
}

static void t_config_changes(ctest_t *test) {
    static const char *const owner_pages[] = {"/money", "/posts", "/system", NULL};
    root_page_ports *ports = &clubd_kit_sim.memory.pages.ports;
    clubd_pagewatch_world world;
    uint64_t since;
    CHECK(test, test_club());
    since = clubd_pagewatch_now(&test_watch);
    test_saved_state = ports->state;
    ports->state = test_state_spy;
    memset(&test_fake_owners, 0, sizeof test_fake_owners);
    test_override_owners = true;
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_owner_list(test, owner_pages, since, CLUBD_PAGEWATCH_GONE);
    test_override_owners = false;
    ports->state = test_saved_state;
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    since = clubd_pagewatch_now(&test_watch);
    world = test_world(test_now, TEST_OFF_SYSTEM_ON | TEST_OFF_POSTS, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/posts", CLUBD_PAGEWATCH_GONE}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    since = clubd_pagewatch_now(&test_watch);
    world = test_world(test_now, TEST_OFF_SYSTEM_ON | TEST_OFF_POSTS, 1u);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
}

static void t_non_event_marks_system_and_store(ctest_t *test) {
    static const char *const sys_miss[] = {"/bar", "/nights", NULL};
    clubd_pagewatch_world world;
    uint64_t since;
    CHECK(test, test_club());
    test_setup_fake_times();
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    since = clubd_pagewatch_now(&test_watch);
    test_keys.state = KEYCARD_LOCKED;
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/posts", CLUBD_PAGEWATCH_CHANGED}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/", CLUBD_PAGEWATCH_CHANGED}, since);
    check_verdict(test, &(test_expect){TEST_STAFF_PERSON, "/", CLUBD_PAGEWATCH_SAME}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
    since = clubd_pagewatch_now(&test_watch);
    test_fake_times.days_unread = 1;
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/system", CLUBD_PAGEWATCH_CHANGED}, since);
    check_owner_list(test, sys_miss, since, CLUBD_PAGEWATCH_SAME);
    since = clubd_pagewatch_now(&test_watch);
    test_have_keys = false;
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/posts", CLUBD_PAGEWATCH_CHANGED}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
    test_restore_times();
}

static void check_club_day_edge(ctest_t *test, int64_t before_s, int64_t after_s) {
    clubd_pagewatch_world world = test_world(before_s, TEST_OFF_SYSTEM_ON, 0);
    clubd_pagewatch_ask ask;
    uint64_t since;
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    since = clubd_pagewatch_now(&test_watch);
    ask = test_ask(TEST_OWNER_PERSON, "/bar", since, before_s + TEST_HALF_MINUTE_S);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.now_utc = after_s;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.by_minute = false;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    world.now_utc = after_s;
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    ask.since = clubd_pagewatch_now(&test_watch);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
}

static void check_by_minute_false_holds(ctest_t *test, int64_t start_s) {
    static const char *const checked[] = {"/", "/bar", "/system", NULL};
    clubd_pagewatch_ask ask = test_ask(TEST_OWNER_PERSON, "/", clubd_pagewatch_now(&test_watch), start_s);
    ask.by_minute = false;
    for (int step = 1; step <= 3; step++) {
        int64_t later = start_s + step * TEST_FULL_MINUTE_S;
        clubd_pagewatch_world world = test_world(later, TEST_OFF_SYSTEM_ON, 0);
        CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
        CHECK(test, clubd_pagewatch_now(&test_watch) > ask.since);
        ask.now_utc = later;
        for (size_t idx = 0; checked[idx] != NULL; idx++) {
            ask.address = core_str_from_cstr(checked[idx]);
            CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
        }
    }
    ask.now_utc = start_s - TEST_FULL_MINUTE_S;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
}

static void t_time_of_day_minute_and_club_day(ctest_t *test) {
    clubd_pagewatch_world world; clubd_pagewatch_ask ask; uint64_t since;
    CHECK(test, test_club()); since = clubd_pagewatch_now(&test_watch);
    ask = test_ask(TEST_OWNER_PERSON, "/", since, test_now + TEST_HALF_MINUTE_S);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    ask.now_utc = test_now + TEST_FULL_MINUTE_S;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.address = core_str_from_cstr("/system"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.address = core_str_from_cstr("/bar"); CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    ask.address = core_str_from_cstr("/"); ask.now_utc = test_now - TEST_FULL_MINUTE_S;
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    world = test_world(test_now + TEST_FULL_MINUTE_S, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    ask.now_utc = test_now + TEST_FULL_MINUTE_S; ask.since = clubd_pagewatch_now(&test_watch);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&test_watch, &ask), CLUBD_PAGEWATCH_SAME);
    check_club_day_edge(test, TEST_DAY_BEFORE_S, TEST_DAY_AFTER_S);
    check_club_day_edge(test, TEST_DST_SPRING_BEFORE_S, TEST_DST_SPRING_AFTER_S);
    check_club_day_edge(test, TEST_DST_FALL_BEFORE_S, TEST_DST_FALL_AFTER_S);
    check_by_minute_false_holds(test, TEST_DST_FALL_AFTER_S);
}

static _Alignas(16) unsigned char test_swap_arena[TEST_SWAP_ARENA_BYTES];
static ev_instance test_swap_shared[EV_MAX_SHARED];
static ev_instance test_swap_all_instances[EV_MAX_SUBSYSTEMS][EV_MAX_INSTANCES];

static void *test_swap_alloc(size_t *used, uint32_t bytes) {
    size_t aligned = ((size_t)bytes + 15u) & ~(size_t)15u;
    void *ptr;
    if (bytes == 0) return NULL;
    if (*used + aligned > sizeof test_swap_arena) return NULL;
    ptr = test_swap_arena + *used;
    *used += aligned;
    return ptr;
}

static bool test_clone_instances(const ev_instance *from, ev_instance *into, uint16_t count, size_t *used) {
    for (uint16_t idx = 0; idx < count; idx++) {
        into[idx] = from[idx];
        if (from[idx].state != NULL) {
            into[idx].state = test_swap_alloc(used, from[idx].state_bytes);
            if (into[idx].state == NULL) return false;
        }
    }
    return true;
}

static void test_replace_module(ev_instance *list, uint16_t count, const ev_module *from, const ev_module *into) {
    for (uint16_t idx = 0; idx < count; idx++) {
        if (list[idx].module == from) list[idx].module = into;
    }
}

static void test_swap_first_selectors(const ev_system *orig, const ev_module *target_module) {
    ev_selector kept;
    test_swap_module = *target_module;
    memcpy(test_swap_selectors, test_swap_module.selectors, test_swap_module.selector_count * sizeof test_swap_selectors[0]);
    kept = test_swap_selectors[0];
    test_swap_selectors[0] = test_swap_selectors[1];
    test_swap_selectors[1] = kept;
    test_swap_module.selectors = test_swap_selectors;
    for (uint16_t sub = 0; sub < orig->subsystem_count; sub++) {
        test_replace_module(test_swap_all_instances[sub], orig->subsystems[sub].instance_count, target_module, &test_swap_module);
    }
    test_replace_module(test_swap_shared, orig->shared_count, target_module, &test_swap_module);
}

static bool test_build_swapped_application(void) {
    const ev_system *orig = club_application.systems[CLUB_VENUE];
    const ev_module *target_module = NULL;
    size_t used = 0;
    test_swap_system = *orig;
    memcpy(test_swap_subsystems, orig->subsystems, orig->subsystem_count * sizeof test_swap_subsystems[0]);
    for (uint16_t sub = 0; sub < orig->subsystem_count; sub++) {
        if (!test_clone_instances(orig->subsystems[sub].instances, test_swap_all_instances[sub],
                                  orig->subsystems[sub].instance_count, &used)) return false;
        test_swap_subsystems[sub].instances = test_swap_all_instances[sub];
        for (uint16_t idx = 0; target_module == NULL && idx < orig->subsystems[sub].instance_count; idx++) {
            if (test_swap_all_instances[sub][idx].module->selector_count >= 2) target_module = test_swap_all_instances[sub][idx].module;
        }
    }
    if (!test_clone_instances(orig->shared, test_swap_shared, orig->shared_count, &used) || target_module == NULL) return false;
    test_swap_first_selectors(orig, target_module);
    test_swap_system.subsystems = test_swap_subsystems;
    test_swap_system.shared = test_swap_shared;
    memcpy(test_swap_systems, club_application.systems, sizeof test_swap_systems);
    test_swap_systems[CLUB_VENUE] = &test_swap_system;
    test_swap_application = club_application;
    test_swap_application.systems = test_swap_systems;
    return true;
}

static void t_start_and_gap(ctest_t *test) {
    clubd_pagewatch_world world;
    uint64_t since;
    uint64_t after_gap;
    CHECK(test, test_club());
    since = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, 0);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since + 1u);
    CHECK(test, !clubd_pagewatch_note(&test_watch, CLUB_MONEY, MONEY_CLOCK_TICK,
                                      evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY) + 5u));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    after_gap = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, after_gap);
    clubd_pagewatch_mark_gap(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/menu", CLUBD_PAGEWATCH_CHANGED}, after_gap);
    since = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/menu", CLUBD_PAGEWATCH_SAME}, since);
}

static void t_exchange_and_restart(ctest_t *test) {
    clubd_pagewatch_world world;
    uint64_t since;
    evhost_swap_args swap_args;
    evhost_swapped swapped;
    CHECK(test, test_club());
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    since = clubd_pagewatch_now(&test_watch);
    CHECK(test, test_build_swapped_application());
    swap_args = (evhost_swap_args){
        .application = &test_swap_application,
        .tables = {.kinds = test_swap_kinds, .kind_cap = TEST_SWAP_KINDS, .refs = test_swap_refs, .ref_cap = TEST_SWAP_REFS,
                   .instances = test_swap_instances, .instance_cap = TEST_SWAP_INSTANCES}};
    CHECK_EQ_U64(test, evhost_swap(&clubd_kit_sim.memory.host, &swap_args, &swapped), EVHOST_OK);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    since = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
    CHECK(test, keys_kit_restart());
    CHECK(test, test_open_follow());
    world = test_world(test_now, TEST_OFF_SYSTEM_ON, 0);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    CHECK(test, clubd_pagewatch_sync(&test_watch, &world));
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_CHANGED}, since);
    since = clubd_pagewatch_now(&test_watch);
    check_verdict(test, &(test_expect){TEST_OWNER_PERSON, "/bar", CLUBD_PAGEWATCH_SAME}, since);
}

static void t_unsure_when_not_initialized(ctest_t *test) {
    static clubd_pagewatch empty;
    clubd_pagewatch_world bad = {0};
    clubd_pagewatch_ask ask = test_ask(TEST_OWNER_PERSON, "/bar", 1u, 0);
    CHECK(test, !clubd_pagewatch_init(&empty, &bad));
    CHECK_EQ_U64(test, clubd_pagewatch_now(&empty), 0);
    CHECK_EQ_U64(test, clubd_pagewatch_state(&empty, &ask), CLUBD_PAGEWATCH_CHANGED);
}

CTEST_SUITE("clubd_pagewatch",
            {"tables_derived_and_room_fits", t_tables_derived_and_room_fits}, {"idle_and_layout_ignored", t_idle_and_layout_ignored},
            {"clock_and_pos_selectors", t_clock_and_pos_selectors}, {"recipe_and_knowhow_selectors", t_recipe_and_knowhow_selectors},
            {"rights_taken_away", t_rights_taken_away}, {"config_changes", t_config_changes},
            {"non_event_marks_system_and_store", t_non_event_marks_system_and_store},
            {"time_of_day_minute_and_club_day", t_time_of_day_minute_and_club_day},
            {"start_and_gap", t_start_and_gap}, {"exchange_and_restart", t_exchange_and_restart},
            {"unsure_when_not_initialized", t_unsure_when_not_initialized})
