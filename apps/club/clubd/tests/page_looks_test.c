#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/look_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "systems/money/pos/items/items.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"

enum { LOOKS_WORDS_BYTES = 160, LOOKS_FIRST_NUMBER = 701, LOOKS_MINUTE_MS = 60000 };

typedef struct looks_change {
    const char *address;
    const char *tool;
    const char *arguments;
    bool anew;
} looks_change;

static char looks_words[LOOKS_WORDS_BYTES];
static char looks_kept[LOOK_KIT_SEATS][PAGE_KIT_REPLY_BYTES];
static uint32_t looks_number;

static const char looks_price[] = "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":";
static const char looks_recipe[] = "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":";

static bool looks_club(void) {
    looks_number = LOOKS_FIRST_NUMBER;
    return till_kit_club("PAGE_BLOCKS=on\n");
}

static bool looks_put(const looks_change *change) {
    int written = snprintf(looks_words, sizeof looks_words, "%s%u%s", change->arguments, (unsigned)looks_number, change->arguments == looks_recipe ? "}]" : "");
    looks_number++;
    return written > 0 && (size_t)written < sizeof looks_words && keys_kit_call("caller01", change->tool, looks_words);
}

static bool looks_alone(const looks_change *change, uint32_t *reads, uint32_t *steps) {
    uint32_t before = clubd_blocks_reads();
    if (!clubd_look_kit_begin(1, change->address, 1) || !look_kit_finish(1)) return false;
    *reads = clubd_blocks_reads() - before;
    *steps = look_kit_steps(1);
    return true;
}

static bool looks_changed_at(const looks_change *change, uint32_t steps) {
    if (!clubd_look_kit_begin(0, change->address, 1)) return false;
    for (uint32_t count = 0; count < steps; count++) {
        if (!look_kit_step(0)) return false;
    }
    return looks_put(change) && look_kit_finish(0);
}

static bool looks_in_one_minute(void) {
    uint64_t gone = (uint64_t)hostsim_wall_ms(&clubd_kit_sim) % LOOKS_MINUTE_MS;
    return gone < LOOKS_MINUTE_MS / 2 || hostsim_run_for(&clubd_kit_sim, LOOKS_MINUTE_MS - gone) == HOSTSIM_RUNNING;
}

static void looks_check(ctest_t *test, const looks_change *change) {
    uint32_t reads = 0;
    uint32_t steps = 0;
    CHECK(test, looks_put(change) && looks_alone(change, &reads, &steps));
    CHECK(test, reads > 0 && steps > 2);
    for (uint32_t place = 2; place < steps; place++) {
        uint32_t before = clubd_blocks_reads();
        uint32_t alone = 0;
        uint32_t ignored = 0;
        CHECK(test, looks_in_one_minute() && looks_changed_at(change, place));
        uint32_t used = clubd_blocks_reads() - before;
        CHECK_EQ_U64(test, used > reads, change->anew);
        CHECK(test, looks_alone(change, &alone, &ignored));
        CHECK_EQ_STR(test, clubd_look_kit_lines(0), clubd_look_kit_lines(1));
    }
}

static void t_a_change_begins_the_page_that_reads_it_anew(ctest_t *test) {
    static const looks_change changes[] = {{"/bar", "pos", looks_price, true},
                                           {"/bar/group/20", "pos", looks_price, true},
                                           {"/bar/104", "pos", looks_price, true},
                                           {"/bar/101", "recipes", looks_recipe, true},
                                           {"/bar", "recipes", looks_recipe, false},
                                           {"/bar/group/10", "recipes", looks_recipe, false},
                                           {"/knowhow", "recipes", looks_recipe, false}};
    CHECK(test, looks_club());
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) looks_check(test, &changes[index]);
}

static bool looks_keep(const char *const *addresses, const uint32_t *people) {
    for (uint32_t seat = 0; seat < LOOK_KIT_SEATS; seat++) {
        if (!clubd_look_kit_begin(seat, addresses[seat], people[seat]) || !look_kit_finish(seat)) return false;
        memcpy(looks_kept[seat], clubd_look_kit_lines(seat), sizeof looks_kept[seat]);
    }
    return true;
}

static bool looks_differ(void) {
    bool price = strstr(looks_kept[0], "_cents\":701") != NULL && strstr(looks_kept[1], "_cents\":701") == NULL;
    return price && strstr(looks_kept[2], "Masks and Mirrors") != NULL && strstr(looks_kept[3], "House gin") != NULL;
}

static void t_looks_step_by_step_keep_their_own_plan(ctest_t *test) {
    static const char *const addresses[LOOK_KIT_SEATS] = {"/bar", "/bar", "/", "/bar/101"};
    static const uint32_t people[LOOK_KIT_SEATS] = {1, 2, 1, 2};
    const looks_change change = {"/bar", "pos", looks_price, true};
    CHECK(test, looks_club() && looks_put(&change) && looks_keep(addresses, people));
    for (uint32_t seat = 0; seat < LOOK_KIT_SEATS; seat++) CHECK(test, clubd_look_kit_begin(seat, addresses[seat], people[seat]));
    for (uint32_t turn = 0; turn < LOOK_KIT_SEATS * LOOK_KIT_STEPS; turn++) (void)look_kit_step(turn % LOOK_KIT_SEATS);
    for (uint32_t seat = 0; seat < LOOK_KIT_SEATS; seat++) {
        CHECK(test, look_kit_finish(seat));
        CHECK_EQ_STR(test, clubd_look_kit_lines(seat), looks_kept[seat]);
    }
    CHECK(test, looks_differ());
}

static void t_a_state_of_a_system_that_is_not_counted_is_refused(ctest_t *test) {
    const root_page_ports *ports = &clubd_kit_sim.memory.pages.ports;
    CHECK(test, looks_club());
    CHECK(test, clubd_page_counted(ports, clubd_plan_homes("bar"), "pos.menu", sizeof(items_menu)) != NULL);
    CHECK(test, clubd_page_counted(ports, clubd_plan_homes("tonight"), "pos.menu", sizeof(items_menu)) == NULL);
    CHECK(test, clubd_page_counted(ports, clubd_plan_homes("product"), "recipes.book", sizeof(recipes_book)) != NULL);
    CHECK(test, clubd_page_counted(ports, clubd_plan_homes("bar"), "recipes.book", sizeof(recipes_book)) == NULL);
    CHECK(test, clubd_page_counted(ports, UINT32_MAX, "venue.nothing", 8) == NULL);
}

CTEST_SUITE("clubd_page_looks", {"a_change_begins_the_page_that_reads_it_anew", t_a_change_begins_the_page_that_reads_it_anew},
            {"looks_step_by_step_keep_their_own_plan", t_looks_step_by_step_keep_their_own_plan},
            {"a_state_of_a_system_that_is_not_counted_is_refused", t_a_state_of_a_system_that_is_not_counted_is_refused})
