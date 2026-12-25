#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_reads.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"

enum { BAR_READS = 5, BAR_PLACE_BYTES = 65488, BAR_ARENA_BYTES = 4096, BAR_WAIT_MS = 120000 };

typedef struct bar_read {
    const face_look *look;
    const char *arguments;
    const char *says;
} bar_read;

static const bar_read bar_reads[BAR_READS] = {{&club_look_pos_list_categories, "{}", "Long drinks"},
                                              {&club_look_pos_list_products, "{\"category\":\"10\"}", "Paper Moon"},
                                              {&club_look_pos_product, "{\"product\":\"101\"}", "Paper Moon"},
                                              {&club_look_pos_check_changes, "{}", "Amber Ale"},
                                              {&club_look_recipes_get, "{\"product\":\"101\"}", "House gin"}};
static face_day_scratch bar_scratch;
static _Alignas(16) unsigned char bar_place[BAR_PLACE_BYTES];
static _Alignas(16) unsigned char bar_arena[BAR_ARENA_BYTES];
static face_day_answer bar_answer;

static const void *bar_state(void *context, const char *name, size_t bytes) {
    return clubd_page_state(context, name, bytes);
}

static bool bar_club(void) {
    return till_kit_club("PAGE_BLOCKS=on\n") &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static bool bar_collected(const bar_read *read) {
    face_day_from from = {.context = &clubd_kit_sim.memory, .state = bar_state, .scratch = &bar_scratch};
    face_day_ask ask = {.look = read->look, .rows = 40, .person = 1, .owner = true};
    core_arena_t arena;
    if (!core_arena_init(&arena, bar_arena, sizeof bar_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(read->arguments), NULL, &ask.arguments, NULL) != JSON_OK) return false;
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

static void t_the_server_has_every_state_the_bar_reads(ctest_t *test) {
    CHECK(test, bar_club());
    for (uint32_t index = 0; index < BAR_READS; index++) {
        CHECK_EQ_STR(test, bar_collected(&bar_reads[index]) && bar_holds(bar_reads[index].says) ? "" : bar_reads[index].look->read, "");
    }
}

static uint64_t bar_events(uint16_t system) {
    return evhost_next_seq(&clubd_kit_sim.memory.host, system);
}

static void t_a_look_notices_a_change_of_the_menu_and_of_the_recipes(ctest_t *test) {
    CHECK(test, bar_club());
    uint64_t store = clubd_page_store(&clubd_kit_sim.memory);
    uint64_t money = bar_events(CLUB_MONEY);
    uint64_t trade = bar_events(CLUB_TRADE);
    uint64_t venue = bar_events(CLUB_VENUE);
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\",\"order\":3"));
    CHECK(test, bar_events(CLUB_MONEY) > money && clubd_page_store(&clubd_kit_sim.memory) > store);
    CHECK(test, hostsim_run_for(&clubd_kit_sim, BAR_WAIT_MS) == HOSTSIM_RUNNING);
    CHECK(test, bar_events(CLUB_TRADE) > trade);
    uint64_t more = bar_events(CLUB_MONEY) - money + bar_events(CLUB_TRADE) - trade + bar_events(CLUB_VENUE) - venue;
    CHECK_EQ_U64(test, clubd_page_store(&clubd_kit_sim.memory) - store, more);
}

CTEST_SUITE("clubd_page_bar", {"the_server_has_every_state_the_bar_reads", t_the_server_has_every_state_the_bar_reads},
            {"a_look_notices_a_change_of_the_menu_and_of_the_recipes", t_a_look_notices_a_change_of_the_menu_and_of_the_recipes})
