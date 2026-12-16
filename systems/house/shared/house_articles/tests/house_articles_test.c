#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/shared/house_articles/house_articles.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 262144, PAYLOAD_BYTES = 256, TITLE_BYTES = 8, EDITOR = 1 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];
static house_articles_state articles_state;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &house_articles_module, .state = &articles_state, .state_bytes = sizeof articles_state},
};

static const ev_subsystem subsystem = {.name = "knowhow", .catalog = &knowhow_catalog};

static bool open_bench(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "house.articles", .area = area, .area_bytes = sizeof area,
                            .system_number = 6};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(&kit, 0, sizeof kit);
    memset(&articles_state, 0, sizeof articles_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static const house_articles_book *book(void) {
    return evtest_state(&kit.bench, "house.articles", NULL);
}

static evtest_rc fold(const knowhow_article_set *set) {
    uint32_t length = (uint32_t)sizeof *set + set->title_bytes;
    evtest_event event = {.kind = KNOWHOW_ARTICLE_SET, .len = length, .payload = payload, .time_us = 1, .stored = true};
    memcpy(payload, set, sizeof *set);
    memset(payload + sizeof *set, 't', set->title_bytes);
    return evtest_kit_fold(&kit, &event);
}

static evtest_rc set_article(uint32_t article, uint32_t version, uint8_t access) {
    knowhow_article_set event = {.article = article, .version = version, .editor = EDITOR, .access = access, .title_bytes = TITLE_BYTES};
    return fold(&event);
}

static uint32_t access_of(uint32_t article) {
    const house_articles_row *row = house_articles_find(book(), article);
    return row == NULL ? 0u : row->access;
}

static void t_the_newest_version_decides_who_may_see_an_article(ctest_t *test) {
    CHECK(test, open_bench());
    CHECK_EQ_U64(test, access_of(17), 0);
    CHECK_EQ_I64(test, set_article(17, 1, KNOWHOW_ACCESS_STAFF), EVTEST_OK);
    CHECK_EQ_I64(test, set_article(18, 1, KNOWHOW_ACCESS_OWNERS), EVTEST_OK);
    CHECK_EQ_U64(test, access_of(17), KNOWHOW_ACCESS_STAFF);
    CHECK_EQ_I64(test, set_article(17, 2, KNOWHOW_ACCESS_OWNERS), EVTEST_OK);
    CHECK_EQ_U64(test, access_of(17), KNOWHOW_ACCESS_OWNERS);
    CHECK_EQ_U64(test, access_of(18), KNOWHOW_ACCESS_OWNERS);
    CHECK_EQ_U64(test, book()->count, 2);
}

static void t_an_old_version_changes_nothing_and_is_counted(ctest_t *test) {
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, set_article(17, 3, KNOWHOW_ACCESS_OWNERS), EVTEST_OK);
    CHECK_EQ_I64(test, set_article(17, 2, KNOWHOW_ACCESS_STAFF), EVTEST_OK);
    CHECK_EQ_I64(test, set_article(17, 3, KNOWHOW_ACCESS_STAFF), EVTEST_OK);
    CHECK_EQ_U64(test, access_of(17), KNOWHOW_ACCESS_OWNERS);
    CHECK_EQ_U64(test, book()->unapplied, 2);
}

static void t_a_wrong_record_opens_nothing(ctest_t *test) {
    static const knowhow_article_set wrong[] = {
        {.article = 0, .version = 1, .editor = EDITOR, .access = 1, .title_bytes = TITLE_BYTES},
        {.article = 5, .version = 0, .editor = EDITOR, .access = 1, .title_bytes = TITLE_BYTES},
        {.article = 5, .version = 1, .editor = 0, .access = 1, .title_bytes = TITLE_BYTES},
        {.article = 5, .version = 1, .editor = EDITOR, .access = 0, .title_bytes = TITLE_BYTES},
        {.article = 5, .version = 1, .editor = EDITOR, .access = 3, .title_bytes = TITLE_BYTES},
        {.article = 5, .version = 1, .editor = EDITOR, .access = 1},
        {.article = 5, .version = 1, .editor = EDITOR, .access = 1, .title_bytes = TITLE_BYTES, .body_bytes = 1},
    };
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, open_bench());
        (void)fold(&wrong[index]);
        CHECK_EQ_U64(test, book()->count, 0);
        CHECK(test, house_articles_find(book(), wrong[index].article) == NULL);
    }
}

static void t_a_full_book_keeps_what_it_has(ctest_t *test) {
    CHECK(test, open_bench());
    for (uint32_t index = 1; index <= HOUSE_ARTICLES_ROWS; index++) (void)set_article(index, 1, KNOWHOW_ACCESS_STAFF);
    CHECK_EQ_U64(test, book()->count, HOUSE_ARTICLES_ROWS);
    CHECK_EQ_I64(test, set_article(9000, 1, KNOWHOW_ACCESS_STAFF), EVTEST_OK);
    CHECK(test, house_articles_find(book(), 9000) == NULL);
    CHECK_EQ_U64(test, book()->unapplied, 1);
    CHECK_EQ_I64(test, set_article(HOUSE_ARTICLES_ROWS, 2, KNOWHOW_ACCESS_OWNERS), EVTEST_OK);
    CHECK_EQ_U64(test, access_of(HOUSE_ARTICLES_ROWS), KNOWHOW_ACCESS_OWNERS);
}

CTEST_SUITE("house_articles",
            {"the_newest_version_decides_who_may_see_an_article", t_the_newest_version_decides_who_may_see_an_article},
            {"an_old_version_changes_nothing_and_is_counted", t_an_old_version_changes_nothing_and_is_counted},
            {"a_wrong_record_opens_nothing", t_a_wrong_record_opens_nothing},
            {"a_full_book_keeps_what_it_has", t_a_full_book_keeps_what_it_has})
