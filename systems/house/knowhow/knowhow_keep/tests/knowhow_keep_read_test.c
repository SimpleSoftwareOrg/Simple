#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

static knowhow_world page_world_full;
static knowhow_world page_world_clean;
static unsigned char page_buf_one[ROWS_TAIL_MAX];
static unsigned char page_buf_two[ROWS_TAIL_MAX];
static rows_data page_test_data;
static char page_test_digits[ROWS_DIGITS_BYTES];

static bool knowhow_read_test_sees(knowhow_keep_read read, uint32_t article) {
    read.article = article;
    return knowhow_keep_sees(&read);
}

static void knowhow_read_test_seed_mixed(knowhow_world *world, bool with_secret) {
    knowhow_keep_article *open_one = NULL;
    knowhow_keep_article *open_two = NULL;
    knowhow_keep_article *secret_one = NULL;
    knowhow_keep_article *secret_two = NULL;
    knowhow_world_text_spec spec_one = {"Open bar", "Open body.", "Step one", "bar", 101, 1};
    knowhow_world_text_spec spec_two = {"Open door", "Door body.", "", "door", 102, 1};
    knowhow_world_text_spec spec_secret = {"ZQ-SECRET-ONE", "Hidden one.", "", "", 201, 1};
    knowhow_world_text_spec spec_secret_two = {"ZQ-SECRET-TWO", "Hidden two.", "", "", 202, 1};
    knowhow_world_reset(world);
    open_one = knowhow_world_add_article(world, 101, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 1000);
    open_two = knowhow_world_add_article(world, 102, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 2000);
    knowhow_world_set_text(world, &spec_one);
    knowhow_world_set_text(world, &spec_two);
    if (!with_secret) return;
    secret_one = knowhow_world_add_article(world, 201, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 500);
    secret_two = knowhow_world_add_article(world, 202, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 1500);
    knowhow_world_set_text(world, &spec_secret);
    knowhow_world_set_text(world, &spec_secret_two);
    open_one->marks.links[open_one->marks.link_count++] = 201;
    open_one->marks.links[open_one->marks.link_count++] = 102;
    open_two->marks.links[open_two->marks.link_count++] = 202;
    secret_one->marks.checked_day = 20700;
    secret_two->marks.everyone = 1;
}

static void knowhow_read_test_check_denied(ctest_t *test, uint32_t person) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, person, 101, 10);
    uint32_t bytes = 99;
    uint32_t before = 99;
    CHECK(test, !knowhow_read_test_sees(read, 101));
    CHECK(test, !knowhow_read_test_sees(read, 201));
    CHECK(test, !knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    bytes = 99;
    CHECK(test, !knowhow_keep_article_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !knowhow_keep_list_before(&read, core_str_from_cstr("101"), &before));
    CHECK_EQ_U64(test, before, 0);
}

static void knowhow_read_test_who_sees_what(ctest_t *test) {
    knowhow_keep_read owner_read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_OWNER, 201, 10);
    knowhow_keep_read staff_read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 201, 10);
    uint32_t bytes = 0;
    knowhow_read_test_seed_mixed(&page_world_full, true);
    CHECK(test, knowhow_read_test_sees(owner_read, 101));
    CHECK(test, knowhow_read_test_sees(owner_read, 201));
    CHECK(test, !knowhow_read_test_sees(owner_read, 999));
    CHECK(test, knowhow_keep_article_collect(&owner_read, page_buf_one, sizeof page_buf_one, &bytes) && bytes > 0u);
    CHECK(test, knowhow_read_test_sees(staff_read, 101));
    CHECK(test, !knowhow_read_test_sees(staff_read, 201));
    CHECK(test, !knowhow_read_test_sees(staff_read, 999));
    CHECK(test, knowhow_keep_article_collect(&staff_read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    knowhow_read_test_check_denied(test, KNOWHOW_WORLD_UNKNOWN);
    knowhow_read_test_check_denied(test, KNOWHOW_WORLD_INACTIVE);
    knowhow_read_test_check_denied(test, 0);
    knowhow_read_test_check_denied(test, 129);
}

static bool knowhow_read_test_named(uint32_t person, uint32_t article, const char *name) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, person, article, 10);
    return core_str_eq(knowhow_keep_title(&read), core_str_from_cstr(name));
}

static void knowhow_read_test_title(ctest_t *test) {
    static const uint32_t strangers[] = {KNOWHOW_WORLD_UNKNOWN, KNOWHOW_WORLD_INACTIVE, 0, 129};
    knowhow_read_test_seed_mixed(&page_world_full, true);
    CHECK(test, knowhow_read_test_named(KNOWHOW_WORLD_OWNER, 101, "Open bar") && knowhow_read_test_named(KNOWHOW_WORLD_OWNER, 201, "ZQ-SECRET-ONE"));
    CHECK(test, knowhow_read_test_named(KNOWHOW_WORLD_STAFF, 101, "Open bar") && knowhow_read_test_named(KNOWHOW_WORLD_STAFF, 201, ""));
    CHECK(test, knowhow_read_test_named(KNOWHOW_WORLD_OWNER, 999, ""));
    for (size_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        CHECK(test, knowhow_read_test_named(strangers[index], 101, "") && knowhow_read_test_named(strangers[index], 201, ""));
    }
    (void)knowhow_world_add_article(&page_world_full, 301, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    CHECK(test, knowhow_read_test_named(KNOWHOW_WORLD_STAFF, 301, "(text not available)"));
}

static void knowhow_read_test_compare_lists(ctest_t *test) {
    for (uint8_t limit = 1; limit <= 40u; limit++) {
        for (uint32_t skip = 0; skip <= 4u; skip++) {
            knowhow_keep_read full_read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, limit);
            knowhow_keep_read clean_read = knowhow_world_read(&page_world_clean, KNOWHOW_WORLD_STAFF, 0, limit);
            uint32_t full_bytes = 0;
            uint32_t clean_bytes = 0;
            full_read.before = skip;
            clean_read.before = skip;
            CHECK(test, knowhow_keep_list_collect(&full_read, page_buf_one, sizeof page_buf_one, &full_bytes));
            CHECK(test, knowhow_keep_list_collect(&clean_read, page_buf_two, sizeof page_buf_two, &clean_bytes));
            CHECK(test, knowhow_world_same_bytes(page_buf_one, full_bytes, page_buf_two, clean_bytes));
        }
    }
}

static void knowhow_read_test_compare_articles(ctest_t *test) {
    static const uint32_t ids[5] = {101, 102, 201, 202, 999};
    for (uint32_t index = 0; index < 5u; index++) {
        knowhow_keep_read full_read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, ids[index], 10);
        knowhow_keep_read clean_read = knowhow_world_read(&page_world_clean, KNOWHOW_WORLD_STAFF, ids[index], 10);
        uint32_t full_bytes = 0;
        uint32_t clean_bytes = 0;
        bool full_ok = knowhow_keep_article_collect(&full_read, page_buf_one, sizeof page_buf_one, &full_bytes);
        bool clean_ok = knowhow_keep_article_collect(&clean_read, page_buf_two, sizeof page_buf_two, &clean_bytes);
        CHECK_EQ_U64(test, full_ok ? 1u : 0u, clean_ok ? 1u : 0u);
        CHECK(test, knowhow_world_same_bytes(page_buf_one, full_bytes, page_buf_two, clean_bytes));
    }
}

static void knowhow_read_test_staff_blind_to_owners_only(ctest_t *test) {
    static const char *const afters[5] = {"101", "102", "201", "202", "999"};
    knowhow_world_person checker = {.name = "ZQ-CHECKER-BOB", .email = "bob@example.invalid", .number = 4, .active = true};
    knowhow_world_person reader = {.name = "ZQ-READER-EVE", .email = "eve@example.invalid", .number = 5, .active = true};
    knowhow_world_person both_links_clean = checker;
    knowhow_read_test_seed_mixed(&page_world_full, true);
    knowhow_read_test_seed_mixed(&page_world_clean, false);
    knowhow_world_add_person(&page_world_full, &both_links_clean);
    knowhow_world_add_person(&page_world_full, &reader);
    knowhow_world_add_person(&page_world_clean, &both_links_clean);
    knowhow_world_add_person(&page_world_clean, &reader);
    page_world_clean.book.articles[0].marks.links[0] = 102;
    page_world_clean.book.articles[0].marks.link_count = 1;
    knowhow_read_test_compare_lists(test);
    knowhow_read_test_compare_articles(test);
    for (uint32_t index = 0; index < 5u; index++) {
        knowhow_keep_read full_read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 10);
        knowhow_keep_read clean_read = knowhow_world_read(&page_world_clean, KNOWHOW_WORLD_STAFF, 0, 10);
        uint32_t full_before = 0;
        uint32_t clean_before = 0;
        bool full_ok = knowhow_keep_list_before(&full_read, core_str_from_cstr(afters[index]), &full_before);
        bool clean_ok = knowhow_keep_list_before(&clean_read, core_str_from_cstr(afters[index]), &clean_before);
        CHECK_EQ_U64(test, full_ok ? 1u : 0u, clean_ok ? 1u : 0u);
        CHECK_EQ_U64(test, full_before, clean_before);
    }
}

static void knowhow_read_test_no_staff_names_for_owner(ctest_t *test) {
    knowhow_keep_article *article = NULL;
    knowhow_world_text_spec spec = {"Policy", "Body text.", "", "ops", 301, 1};
    knowhow_world_person checker = {.name = "ZQ-CHECKER-MARK", .email = "check@example.invalid",
                                       .number = 4, .active = true};
    knowhow_keep_read read;
    uint32_t bytes = 0;
    rows_data data;
    knowhow_world_reset(&page_world_full);
    knowhow_world_add_person(&page_world_full, &checker);
    article = knowhow_world_add_article(&page_world_full, 301, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    article->marks.checker = 4;
    article->marks.checked_version = 1;
    article->marks.checked_day = 20700;
    knowhow_world_set_text(&page_world_full, &spec);
    knowhow_world_add_receipt(&page_world_full, 301, 1, KNOWHOW_WORLD_STAFF);
    read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_OWNER, 301, 10);
    CHECK(test, knowhow_keep_article_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_article_table, page_buf_one, bytes, &data));
    CHECK(test, !knowhow_world_contains(page_buf_one, bytes, "ZQ-WRITER-OLGA"));
    CHECK(test, !knowhow_world_contains(page_buf_one, bytes, "ZQ-CHECKER-MARK"));
    CHECK(test, !knowhow_world_contains(page_buf_one, bytes, "ZQ-READER-SAM"));
    CHECK(test, knowhow_keep_list_collect(&read, page_buf_two, sizeof page_buf_two, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, page_buf_two, bytes, &data));
    CHECK(test, !knowhow_world_contains(page_buf_two, bytes, "ZQ-WRITER-OLGA"));
}

static void knowhow_read_test_seed_41(knowhow_world *world) {
    char title[24];
    knowhow_world_reset(world);
    for (uint32_t index = 1; index <= 41u; index++) {
        knowhow_world_text_spec spec = {title, "Body.", "", "", index, 1};
        (void)snprintf(title, sizeof title, "Guide %u", index);
        (void)knowhow_world_add_article(world, index, KNOWHOW_ACCESS_STAFF,
                                           knowhow_world_time_us + (int64_t)index * 1000);
        knowhow_world_set_text(world, &spec);
    }
}

static core_str_t knowhow_read_test_mark_seen(ctest_t *test, const rows_data *data, uint32_t seen[42]) {
    rows_place place = {0};
    core_str_t last = {0};
    while (rows_data_next(data, &place)) {
        core_str_t text = knowhow_world_cell(data, place, "id", page_test_digits);
        knowhow_keep_read place_of = {0};
        CHECK(test, knowhow_keep_from_text(text, &place_of));
        uint32_t number = place_of.article;
        CHECK(test, number >= 1u && number <= 41u);
        seen[number]++;
        last = text;
    }
    return last;
}

static void knowhow_read_test_walk_41_in_7s(ctest_t *test) {
    static const uint32_t wants_rest[6] = {34, 27, 20, 13, 6, 0};
    uint32_t seen[42] = {0};
    uint32_t before = 0;
    knowhow_read_test_seed_41(&page_world_full);
    for (uint32_t step = 0; step < 6u; step++) {
        knowhow_keep_read read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 7);
        uint32_t bytes = 0;
        core_str_t last;
        read.before = before;
        CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
        CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, page_buf_one, bytes, &page_test_data));
        CHECK_EQ_U64(test, rows_data_rest(&page_test_data, (rows_place){0, bytes}, KNOWHOW_COLUMNS_SHAPE_PAGE),
                     wants_rest[step]);
        last = knowhow_read_test_mark_seen(test, &page_test_data, seen);
        if (step < 5u) CHECK(test, knowhow_keep_list_before(&read, last, &before));
    }
    for (uint32_t index = 1; index <= 41u; index++) CHECK_EQ_U64(test, seen[index], 1);
}

static void knowhow_read_test_change_and_archive(ctest_t *test) {
    knowhow_keep_read read;
    uint32_t bytes = 0;
    rows_data data;
    rows_place place = {0};
    knowhow_read_test_seed_41(&page_world_full);
    page_world_full.book.articles[0].changed_us = knowhow_world_time_us + 999999;
    page_world_full.book.articles[40].marks.archived = 1;
    read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 3);
    CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, page_buf_one, bytes, &data));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, KNOWHOW_COLUMNS_SHAPE_PAGE), 37);
    CHECK(test, rows_data_next(&data, &place) && knowhow_world_cell_is(&data, place, "id", "1"));
    CHECK(test, rows_data_next(&data, &place) && knowhow_world_cell_is(&data, place, "id", "40"));
    CHECK(test, rows_data_next(&data, &place) && knowhow_world_cell_is(&data, place, "id", "39"));
}

static bool knowhow_read_test_page_holds(uint32_t bytes, const char *words) {
    return knowhow_world_contains(page_buf_one, bytes, words);
}

static void knowhow_read_test_a_look_sees_all(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, 0, 202, 10);
    uint32_t bytes = 0;
    knowhow_read_test_seed_mixed(&page_world_full, true);
    read.looks = true;
    CHECK(test, knowhow_read_test_sees(read, 101));
    CHECK(test, knowhow_read_test_sees(read, 201));
    CHECK(test, !knowhow_read_test_sees(read, 999));
    CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK(test, knowhow_read_test_page_holds(bytes, "ZQ-SECRET-TWO"));
    const char *row = knowhow_world_row(&knowhow_keep_page_table, page_buf_one, bytes);
    CHECK(test, strstr(row, "\"to_read\":false,\"other_year\":false,\"to_read_count\":0,") != NULL);
}

static void knowhow_read_test_a_look_is_asked_nothing(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, 0, 202, 10);
    uint32_t bytes = 0;
    knowhow_read_test_seed_mixed(&page_world_full, true);
    read.looks = true;
    CHECK(test, knowhow_keep_article_collect(&read, page_buf_one, sizeof page_buf_one, &bytes) && bytes > 0u);
    CHECK(test, strstr(knowhow_world_row(&knowhow_keep_article_table, page_buf_one, bytes), "\"asked\":false,") != NULL);
    CHECK(test, strstr(knowhow_world_row(&knowhow_keep_article_table, page_buf_one, bytes), "\"confirm\":\"none\"") != NULL);
    read.to_read = KNOWHOW_KEEP_WANT_TO_READ;
    CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes) && bytes == 0u);
    read.person = KNOWHOW_WORLD_OWNER;
    CHECK(test, !knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK(test, !knowhow_read_test_sees(read, 101));
}

static const char *knowhow_read_test_row(uint32_t person, knowhow_keep_want to_read) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, person, 0, 10);
    uint32_t bytes = 0;
    read.to_read = to_read;
    if (!knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes)) return "no answer";
    return knowhow_world_row(&knowhow_keep_page_table, page_buf_one, bytes);
}

static void knowhow_read_test_facts_of_a_row(ctest_t *test) {
    knowhow_world_text_spec spec = {"Barrel", "Body.", "", "bar, evening", 401, 1};
    knowhow_world_reset(&page_world_full);
    knowhow_keep_article *article = knowhow_world_add_article(&page_world_full, 401, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    CHECK_EQ_STR(test, knowhow_read_test_row(KNOWHOW_WORLD_OWNER, KNOWHOW_KEEP_WANT_ALL),
                 "{\"id\":\"401\",\"to_article\":\"article:401\",\"changed_day\":20798,\"version_number\":1,\"owners_only\":false,"
                 "\"to_read\":false,\"other_year\":false,\"to_read_count\":0,\"title\":null,\"tags\":null,\"more_tags\":null}");
    knowhow_world_set_text(&page_world_full, &spec);
    article->access = KNOWHOW_ACCESS_OWNERS;
    article->marks.everyone = 1;
    CHECK_EQ_STR(test, knowhow_read_test_row(KNOWHOW_WORLD_OWNER, KNOWHOW_KEEP_WANT_ALL),
                 "{\"id\":\"401\",\"to_article\":\"article:401\",\"title\":\"Barrel\",\"tags\":\"bar, evening\",\"more_tags\":false,"
                 "\"changed_day\":20798,"
                 "\"version_number\":1,\"owners_only\":true,\"to_read\":true,\"other_year\":false,\"to_read_count\":1}");
    CHECK_EQ_STR(test, knowhow_read_test_row(KNOWHOW_WORLD_OWNER, KNOWHOW_KEEP_WANT_REST), "");
}

static void knowhow_read_test_another_year_is_told(ctest_t *test) {
    static const int64_t nows[] = {1797000000, 1798759000, 1798761600, 1735689600};
    static const bool others[] = {false, true, true, true};
    knowhow_keep_read read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 10);
    knowhow_world_reset(&page_world_full);
    (void)knowhow_world_add_article(&page_world_full, 401, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    for (uint32_t index = 0; index < sizeof nows / sizeof nows[0]; index++) {
        uint32_t bytes = 0;
        read.now_utc = nows[index];
        CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
        const char *row = knowhow_world_row(&knowhow_keep_page_table, page_buf_one, bytes);
        CHECK(test, strstr(row, others[index] ? "\"other_year\":true" : "\"other_year\":false") != NULL);
    }
}

static void knowhow_read_test_every_column_is_a_fact(ctest_t *test) {
    CHECK(test, rows_table_sound(&knowhow_keep_page_table) && rows_table_sound(&knowhow_keep_article_table));
    CHECK(test, rows_table_facts(&knowhow_keep_page_table));
    CHECK(test, rows_table_facts(&knowhow_keep_article_table));
}

static uint32_t knowhow_read_test_ids(uint32_t person, bool looks, knowhow_keep_want to_read, uint32_t *out) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, person, 0, 40);
    rows_data data;
    rows_place place = {0};
    uint32_t bytes = 0;
    uint32_t count = 0;
    read.looks = looks;
    read.to_read = to_read;
    if (!knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes)) return UINT32_MAX;
    if (bytes == 0u) return 0u;
    if (!knowhow_world_open_clean(&knowhow_keep_page_table, page_buf_one, bytes, &data)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) {
        knowhow_keep_read parsed = {0};
        if (!knowhow_keep_from_text(knowhow_world_cell(&data, place, "id", page_test_digits), &parsed)) return UINT32_MAX;
        if (count < 40u) out[count++] = parsed.article;
    }
    return count;
}

static uint32_t knowhow_read_test_mask(const uint32_t *ids, uint32_t count) {
    uint32_t mask = 0;
    for (uint32_t index = 0; index < count; index++) mask |= 1u << (ids[index] - 1u);
    return mask;
}

static void knowhow_read_test_seed_twelve(void) {
    knowhow_world_reset(&page_world_full);
    for (uint32_t index = 1; index <= 12u; index++) {
        uint8_t access = index == 6u ? KNOWHOW_ACCESS_OWNERS : KNOWHOW_ACCESS_STAFF;
        knowhow_keep_article *article = knowhow_world_add_article(&page_world_full, index, access,
                                                                  knowhow_world_time_us + (int64_t)index * 1000);
        knowhow_world_text_spec spec = {"Guide", "Body.", "", "bar", index, 1};
        knowhow_world_set_text(&page_world_full, &spec);
        if (index <= 5u) article->marks.everyone = 1;
        if (index == 4u || index == 5u) {
            knowhow_world_add_receipt(&page_world_full, index, 1, KNOWHOW_WORLD_OWNER);
            knowhow_world_add_receipt(&page_world_full, index, 1, KNOWHOW_WORLD_STAFF);
        }
    }
}

typedef struct knowhow_split_want {
    uint32_t person;
    uint32_t want_one;
    uint32_t want_two;
    bool looks;
    uint8_t reserved[3];
} knowhow_split_want;

static void knowhow_read_test_check_split(ctest_t *test, const knowhow_split_want *want) {
    static uint32_t ids[40];
    uint32_t count_all = knowhow_read_test_ids(want->person, want->looks, KNOWHOW_KEEP_WANT_ALL, ids);
    uint32_t mask_all = knowhow_read_test_mask(ids, count_all);
    uint32_t count_one = knowhow_read_test_ids(want->person, want->looks, KNOWHOW_KEEP_WANT_TO_READ, ids);
    uint32_t mask_one = knowhow_read_test_mask(ids, count_one);
    uint32_t count_two = knowhow_read_test_ids(want->person, want->looks, KNOWHOW_KEEP_WANT_REST, ids);
    uint32_t mask_two = knowhow_read_test_mask(ids, count_two);
    CHECK_EQ_U64(test, count_one, want->want_one);
    CHECK_EQ_U64(test, count_two, want->want_two);
    CHECK_EQ_U64(test, count_all, want->want_one + want->want_two);
    CHECK_EQ_U64(test, mask_one & mask_two, 0);
    CHECK_EQ_U64(test, mask_one | mask_two, mask_all);
}

static void t_waiting_and_the_rest_are_everything_once(ctest_t *test) {
    const knowhow_split_want owner = {.person = KNOWHOW_WORLD_OWNER, .want_one = 3, .want_two = 9};
    const knowhow_split_want staff = {.person = KNOWHOW_WORLD_STAFF, .want_one = 3, .want_two = 8};
    const knowhow_split_want viewer = {.want_one = 0, .want_two = 12, .looks = true};
    knowhow_read_test_seed_twelve();
    knowhow_read_test_check_split(test, &owner);
    knowhow_read_test_check_split(test, &staff);
    knowhow_read_test_check_split(test, &viewer);
}

static void t_an_article_moves_from_one_list_to_the_other_after_the_press(ctest_t *test) {
    uint32_t ids[40] = {0};
    knowhow_read_test_seed_twelve();
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_TO_READ, ids), 3);
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_REST, ids), 8);
    knowhow_world_add_receipt(&page_world_full, 1, 1, KNOWHOW_WORLD_STAFF);
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_TO_READ, ids), 2);
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_REST, ids), 9);
    page_world_full.book.articles[0].latest = 2;
    page_world_full.book.articles[0].versions[0].number = 2;
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_TO_READ, ids), 3);
    CHECK_EQ_U64(test, knowhow_read_test_ids(KNOWHOW_WORLD_STAFF, false, KNOWHOW_KEEP_WANT_REST, ids), 8);
}

static void t_every_row_tells_how_many_are_to_read(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 1);
    static const knowhow_keep_want wants[] = {KNOWHOW_KEEP_WANT_ALL, KNOWHOW_KEEP_WANT_TO_READ, KNOWHOW_KEEP_WANT_REST};
    knowhow_read_test_seed_twelve();
    for (uint32_t index = 0; index < 3u; index++) {
        uint32_t bytes = 0;
        read.to_read = wants[index];
        CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
        CHECK(test, strstr(knowhow_world_row(&knowhow_keep_page_table, page_buf_one, bytes), "\"to_read_count\":3") != NULL);
    }
}

static void knowhow_read_test_check_cut(ctest_t *test, uint32_t before, uint64_t left_out) {
    knowhow_keep_read read = knowhow_world_read(&page_world_full, KNOWHOW_WORLD_STAFF, 0, 2);
    rows_data data;
    rows_place place = {0};
    uint32_t bytes = 0;
    uint32_t rows = 0;
    read.to_read = KNOWHOW_KEEP_WANT_TO_READ;
    read.before = before;
    CHECK(test, knowhow_keep_list_collect(&read, page_buf_one, sizeof page_buf_one, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, page_buf_one, bytes, &data));
    for (; rows_data_next(&data, &place); rows++) CHECK(test, knowhow_world_cell_is(&data, place, "to_read_count", "3"));
    CHECK_EQ_U64(test, rows, before == 0u ? 2 : 1);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, data.table->shape), left_out);
}

static void t_a_list_that_was_cut_still_counts_all_that_is_to_read(ctest_t *test) {
    knowhow_read_test_seed_twelve();
    knowhow_read_test_check_cut(test, 0, 1);
    knowhow_read_test_check_cut(test, 2, 0);
}

CTEST_SUITE("knowhow_keep_read",
            {"waiting_and_the_rest_are_everything_once", t_waiting_and_the_rest_are_everything_once},
            {"an_article_moves_from_one_list_to_the_other_after_the_press",
             t_an_article_moves_from_one_list_to_the_other_after_the_press},
            {"a_look_sees_all", knowhow_read_test_a_look_sees_all},
            {"a_look_is_asked_nothing", knowhow_read_test_a_look_is_asked_nothing},
            {"facts_of_a_row", knowhow_read_test_facts_of_a_row},
            {"another_year_is_told", knowhow_read_test_another_year_is_told},
            {"every_column_is_a_fact", knowhow_read_test_every_column_is_a_fact},
            {"every_row_tells_how_many_are_to_read", t_every_row_tells_how_many_are_to_read},
            {"a_list_that_was_cut_still_counts_all_that_is_to_read", t_a_list_that_was_cut_still_counts_all_that_is_to_read},
            {"who_sees_what", knowhow_read_test_who_sees_what},
            {"title", knowhow_read_test_title},
            {"staff_blind_to_owners_only", knowhow_read_test_staff_blind_to_owners_only},
            {"no_staff_names_for_owner", knowhow_read_test_no_staff_names_for_owner},
            {"walk_41_in_7s", knowhow_read_test_walk_41_in_7s},
            {"change_and_archive", knowhow_read_test_change_and_archive})
