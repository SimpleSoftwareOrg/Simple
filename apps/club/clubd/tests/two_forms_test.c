#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/file/clubd_file_keys.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/clubd_root.h"
#include "apps/club/host/club_rooms.h"
#include "ctest/ctest.h"
#include "lib/drv/rootapp/rootapp.h"

extern const rootapp_export simple_application;

static root_config config;
static evhost_config host;
static ev_application application;
static root_key_page keys;
static root_club_page page;

static size_t first_difference(const void *expected, const void *filed, size_t bytes) {
    const unsigned char *left = expected;
    const unsigned char *right = filed;
    size_t place = 0;
    while (place < bytes && left[place] == right[place]) place++;
    return place;
}

static void take_equal_text(const char **own, const char *filed) {
    if (*own != NULL && filed != NULL && strcmp(*own, filed) == 0) *own = filed;
}

static void settings_take_equal_texts(const root_config *filed) {
    take_equal_text(&config.program, filed->program);
    take_equal_text(&config.keys_selector, filed->keys_selector);
    take_equal_text(&config.endpoints_selector, filed->endpoints_selector);
    take_equal_text(&config.pace_selector, filed->pace_selector);
    take_equal_text(&config.kept.selector, filed->kept.selector);
}

static void t_the_settings_differ_in_what_holds_memory_alone(ctest_t *test) {
    const root_config *filed = simple_application.config;
    memcpy(&config, &clubd_root_config, sizeof config);
    settings_take_equal_texts(filed);
    config.host = filed->host;
    config.media_fate.context = filed->media_fate.context;
    config.key_page = filed->key_page;
    config.club_page = filed->club_page;
    CHECK_EQ_U64(test, first_difference(&config, filed, sizeof config), sizeof config);
    CHECK(test, filed->host != NULL && filed->media_fate.context != NULL);
    CHECK(test, filed->key_page != NULL && filed->club_page != NULL);
}

static void t_the_hosts_differ_in_their_memory_alone(ctest_t *test) {
    const evhost_config *filed = simple_application.config->host;
    memcpy(&host, clubd_root_config.host, sizeof host);
    host.application = filed->application;
    host.tables = filed->tables;
    host.memory = filed->memory;
    host.scratch = filed->scratch;
    host.head_rows = filed->head_rows;
    CHECK_EQ_U64(test, first_difference(&host, filed, sizeof host), sizeof host);
    memcpy(&application, clubd_root_config.host->application, sizeof application);
    take_equal_text(&application.name, filed->application->name);
    application.systems = filed->application->systems;
    CHECK_EQ_U64(test, first_difference(&application, filed->application, sizeof application), sizeof application);
}

static void t_the_key_pages_differ_in_their_system_alone(ctest_t *test) {
    memcpy(&keys, &clubd_key_page, sizeof keys);
    keys.asks.context = clubd_file_key_page.asks.context;
    keys.screen.context = clubd_file_key_page.screen.context;
    CHECK_EQ_U64(test, first_difference(keys.asks.ops, clubd_file_key_page.asks.ops, sizeof *keys.asks.ops), sizeof *keys.asks.ops);
    CHECK_EQ_U64(test, first_difference(keys.events.ops, clubd_file_key_page.events.ops, sizeof *keys.events.ops), sizeof *keys.events.ops);
    keys.asks.ops = clubd_file_key_page.asks.ops;
    keys.events.ops = clubd_file_key_page.events.ops;
    CHECK_EQ_U64(test, first_difference(&keys, &clubd_file_key_page, sizeof keys), sizeof keys);
    CHECK(test, clubd_file_key_page.asks.context != NULL && clubd_file_key_page.screen.context != NULL);
}

static bool answers_all(const pageserve_asks *asks) {
    const pageserve_asks_ops *ops = asks->ops;
    return ops != NULL && ops->person != NULL && ops->begin != NULL && ops->step != NULL && ops->drop != NULL &&
           ops->page_name != NULL && ops->slowest_read != NULL;
}

static void page_takes_room(const root_club_page *linked, const root_club_page *filed) {
    memcpy(&page, linked, sizeof page);
    take_equal_text(&page.files_mark, filed->files_mark);
    page.asks.context = NULL;
    page.presses.context = NULL;
    page.told = filed->told;
    page.under_way = filed->under_way;
    page.room_bytes = sizeof(clubd_page_room);
    page.room_align = _Alignof(clubd_page_room);
}

static void t_the_first_pages_differ_in_their_room_alone(ctest_t *test) {
    const root_club_page *filed = simple_application.config->club_page;
    page_takes_room(clubd_root_config.club_page, filed);
    CHECK(test, page.asks.ops->turn_to == NULL && filed->asks.ops->turn_to == NULL);
    page.asks.ops = filed->asks.ops;
    page.owned = filed->owned;
    page.check = filed->check;
    page.switched = filed->switched;
    CHECK_EQ_U64(test, first_difference(&page, filed, sizeof page), sizeof page);
    CHECK(test, answers_all(&filed->asks) && filed->told != NULL && filed->owned != NULL);
    CHECK(test, clubd_root_config.club_page->check != NULL && filed->check == clubd_page_room_check);
    CHECK(test, filed->under_way != NULL && filed->switched != NULL);
}

static void t_the_pages_of_blocks_differ_in_their_room_alone(ctest_t *test) {
    const root_club_page *filed = simple_application.config->club_page->switched;
    const pageserve_presses_ops *ops = filed->presses.ops;
    page_takes_room(clubd_root_config.club_page->switched, filed);
    CHECK_EQ_U64(test, first_difference(page.asks.ops, filed->asks.ops, sizeof *page.asks.ops), sizeof *page.asks.ops);
    page.asks.ops = filed->asks.ops;
    page.presses.ops = ops;
    CHECK_EQ_U64(test, first_difference(&page, filed, sizeof page), sizeof page);
    CHECK(test, ops != NULL && ops->begin != NULL && ops->step != NULL && ops->drop != NULL);
    CHECK(test, filed->told != NULL && filed->under_way != NULL);
}

static void t_the_room_of_the_host_is_no_smaller_than_the_linked_one(ctest_t *test) {
    CHECK(test, club_rooms[1].plan.kind_cap >= club_host.tables.kind_cap && club_rooms[1].plan.ref_cap >= club_host.tables.ref_cap);
    CHECK(test, club_rooms[1].plan.instance_cap >= club_host.tables.instance_cap && club_rooms[1].head_cap >= club_host.head_cap);
    CHECK(test, club_rooms[1].memory.size >= club_host.memory.size && club_rooms[1].scratch_bytes >= club_host.scratch_bytes);
    CHECK(test, club_host_rooms.page_rooms[1].bytes >= sizeof(clubd_page_room));
}

static void t_the_host_takes_nothing_that_is_meant_for_tests(ctest_t *test) {
    CHECK(test, !club_host_rooms.own_folder_allowed);
    CHECK(test, !club_host_rooms.local_allowed);
}

CTEST_SUITE("club_two_forms",
            {"the_settings_differ_in_what_holds_memory_alone", t_the_settings_differ_in_what_holds_memory_alone},
            {"the_hosts_differ_in_their_memory_alone", t_the_hosts_differ_in_their_memory_alone},
            {"the_key_pages_differ_in_their_system_alone", t_the_key_pages_differ_in_their_system_alone},
            {"the_first_pages_differ_in_their_room_alone", t_the_first_pages_differ_in_their_room_alone},
            {"the_pages_of_blocks_differ_in_their_room_alone", t_the_pages_of_blocks_differ_in_their_room_alone},
            {"the_room_of_the_host_is_no_smaller_than_the_linked_one", t_the_room_of_the_host_is_no_smaller_than_the_linked_one},
            {"the_host_takes_nothing_that_is_meant_for_tests", t_the_host_takes_nothing_that_is_meant_for_tests})
