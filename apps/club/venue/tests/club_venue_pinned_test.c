#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"

static icash_tills_set tills;
static viva_config_set config;
static club_venue_brands brands;

static const char good[] = "5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club";
static const char other[] = "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Кафе Пример";
static const uint8_t good_id[16] = {0x5c, 0x1d, 0x2e, 0x3f, 0x4a, 0x5b, 0x4c, 0x6d, 0x8e, 0x7f, 0x90, 0xa1, 0xb2, 0xc3, 0xd4, 0xe5};
static const uint8_t other_id[16] = {0x6d, 0x2e, 0x3f, 0x4a, 0x5b, 0x6c, 0x4d, 0x7e, 0x9f, 0x80, 0xa1, 0xb2, 0xc3, 0xd4, 0xe5, 0xf6};

static core_str_t text_of(const char *text) { return text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text); }

static club_venue_rule tills_of(const char *const texts[CLUB_VENUE_ICASH_KEYS]) {
    core_str_t values[CLUB_VENUE_ICASH_KEYS];
    for (size_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) values[key] = text_of(texts[key]);
    return club_venue_tills(values, &tills).rule;
}

static bool tills_refused(const char *const texts[CLUB_VENUE_ICASH_KEYS]) {
    static icash_tills_set zero;
    return tills_of(texts) != VENUE_OK && memcmp(&tills, &zero, sizeof zero) == 0;
}

static bool tills_unconfigured(const char *const texts[CLUB_VENUE_ICASH_KEYS]) {
    static icash_tills_set zero;
    return tills_of(texts) == VENUE_OK && memcmp(&tills, &zero, sizeof zero) == 0;
}

static bool viva_refused(const char *terminals, const char *from) {
    static viva_config_set zero;
    return club_venue_viva(text_of(terminals), text_of(from), &config).rule != VENUE_OK && memcmp(&config, &zero, sizeof zero) == 0;
}

static bool viva_unconfigured(const char *terminals, const char *from) {
    static viva_config_set zero;
    return club_venue_viva(text_of(terminals), text_of(from), &config).rule == VENUE_OK && memcmp(&config, &zero, sizeof zero) == 0;
}

static club_venue_rule brands_of(const char *first, const char *second, uint8_t second_slot) {
    core_str_t values[CLUB_VENUE_BRAND_KEYS];
    memset(values, 0, sizeof values);
    values[0] = text_of(first);
    if (second_slot < CLUB_VENUE_BRAND_KEYS) values[second_slot] = text_of(second);
    return club_venue_brands_parse(values, &brands).rule;
}

static bool brands_refused(const char *first, const char *second, uint8_t second_slot) {
    static club_venue_brands zero;
    return brands_of(first, second, second_slot) != VENUE_OK && memcmp(&brands, &zero, sizeof zero) == 0;
}

static bool tip_is(size_t index, const char *text) {
    size_t length = strlen(text);
    return tills.tip_bytes[index] == length && memcmp(&tills.tip[index * ICASH_TILLS_TIP_BYTES], text, length) == 0;
}

typedef struct pinned_row {
    const uint8_t *outside;
    uint8_t brand;
    const char *url;
    const char *name;
} pinned_row;

static bool row_is(size_t index, pinned_row want) {
    const d1_brand_row *row = &brands.rows[index];
    if (memcmp(row->outside, want.outside, sizeof row->outside) != 0 || row->brand != want.brand) return false;
    if (row->url_bytes != strlen(want.url) || memcmp(row->url, want.url, strlen(want.url)) != 0) return false;
    return row->name_bytes == strlen(want.name) && memcmp(row->name, want.name, strlen(want.name)) == 0;
}

static void t_a_small_icash_map_is_read_as_the_old_loader_read_it(ctest_t *test) {
    CHECK_EQ_U64(test, tills_of((const char *const[]){"1,5", "4", "1", "3,7", "TIP-1,9001"}), VENUE_OK);
    CHECK_EQ_U64(test, tills.door_count, 2);
    CHECK_EQ_U64(test, tills.door[0], 1);
    CHECK_EQ_U64(test, tills.door[1], 5);
    CHECK_EQ_U64(test, tills.bar_count, 1);
    CHECK_EQ_U64(test, tills.bar[0], 4);
    CHECK_EQ_U64(test, tills.cash_count, 1);
    CHECK_EQ_U64(test, tills.cash[0], 1);
    CHECK_EQ_U64(test, tills.card_count, 2);
    CHECK_EQ_U64(test, tills.card[0], 3);
    CHECK_EQ_U64(test, tills.card[1], 7);
    CHECK_EQ_U64(test, tills.tip_count, 2);
    CHECK(test, tip_is(0, "TIP-1"));
    CHECK(test, tip_is(1, "9001"));
}

static void t_a_full_icash_map_is_read_as_the_old_loader_read_it(ctest_t *test) {
    CHECK_EQ_U64(test, tills_of((const char *const[]){"1,2,3,4,5,6,7,8", "4294967295", "9", "10", "!,~,a,12345678901234567890"}),
                 VENUE_OK);
    CHECK_EQ_U64(test, tills.door_count, 8);
    for (uint32_t index = 0; index < 8; index++) CHECK_EQ_U64(test, tills.door[index], index + 1u);
    CHECK_EQ_U64(test, tills.bar_count, 1);
    CHECK_EQ_U64(test, tills.bar[0], 4294967295u);
    CHECK_EQ_U64(test, tills.cash_count, 1);
    CHECK_EQ_U64(test, tills.cash[0], 9);
    CHECK_EQ_U64(test, tills.card_count, 1);
    CHECK_EQ_U64(test, tills.card[0], 10);
    CHECK_EQ_U64(test, tills.tip_count, 4);
    CHECK(test, tip_is(0, "!"));
    CHECK(test, tip_is(1, "~"));
    CHECK(test, tip_is(2, "a"));
    CHECK(test, tip_is(3, "12345678901234567890"));
}

static void t_the_icash_maps_left_unset_or_refused_whole_stay_so(ctest_t *test) {
    CHECK(test, tills_unconfigured((const char *const[]){NULL, NULL, NULL, NULL, NULL}));
    CHECK(test, tills_unconfigured((const char *const[]){"", "", "", "", ""}));
    CHECK(test, tills_refused((const char *const[]){"1", NULL, "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1", "", "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"01", "4", "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4294967296", "1", "3", "T"}));
}

static void t_the_icash_lists_the_old_loader_refused_are_refused(ctest_t *test) {
    CHECK(test, tills_refused((const char *const[]){"1,2,3,4,5,6,7,8,9", "10", "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1,1", "4", "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1,4", "4", "1", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4", "1,3", "3", "T"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4", "1", "3", "A,B,C,D,E"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4", "1", "3", "123456789012345678901"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4", "1", "3", "T,"}));
    CHECK(test, tills_refused((const char *const[]){"1", "4", "1", "3", "T\x7f"}));
}

static void t_the_viva_config_is_read_as_the_old_loader_read_it(ctest_t *test) {
    CHECK_EQ_U64(test, club_venue_viva(text_of("16000001,16000002"), text_of("2025-01-01"), &config).rule, VENUE_OK);
    CHECK_EQ_U64(test, config.terminal_count, 2);
    CHECK_EQ_U64(test, config.terminals[0], 16000001);
    CHECK_EQ_U64(test, config.terminals[1], 16000002);
    CHECK_EQ_U64(test, config.start_set, 1);
    CHECK_EQ_U64(test, (uint64_t)config.start_day, 20089);
    CHECK_EQ_U64(test, club_venue_viva(text_of("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16"), text_of(NULL), &config).rule, VENUE_OK);
    CHECK_EQ_U64(test, config.terminal_count, 16);
    for (uint32_t index = 0; index < 16; index++) CHECK_EQ_U64(test, config.terminals[index], index + 1u);
    CHECK_EQ_U64(test, config.start_set, 0);
    CHECK_EQ_U64(test, (uint64_t)config.start_day, 0);
    CHECK(test, viva_unconfigured(NULL, NULL));
    CHECK(test, viva_unconfigured("", ""));
}

static void t_the_viva_configs_the_old_loader_refused_are_refused(ctest_t *test) {
    CHECK(test, viva_refused("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17", NULL));
    CHECK(test, viva_refused("7,7", NULL));
    CHECK(test, viva_refused("07", NULL));
    CHECK(test, viva_refused("1,", NULL));
    CHECK(test, viva_refused("4294967296", NULL));
    CHECK(test, viva_refused("1", "2025-02-30"));
}

static void t_the_d1_brands_are_read_as_the_old_loader_read_them(ctest_t *test) {
    static club_venue_brands zero;
    CHECK_EQ_U64(test, brands_of(good, other, 4), VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 2);
    CHECK(test, row_is(0, (pinned_row){good_id, 1, "https://club.example/events", "Example Club"}));
    CHECK(test, row_is(1, (pinned_row){other_id, 5, "https://cafe.example/program", "Кафе Пример"}));
    CHECK_EQ_U64(test, brands_of(NULL, other, 7), VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 1);
    CHECK(test, row_is(0, (pinned_row){other_id, 8, "https://cafe.example/program", "Кафе Пример"}));
    CHECK_EQ_U64(test, brands_of("6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u  spaced name ", NULL, 8), VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 1);
    CHECK(test, row_is(0, (pinned_row){other_id, 1, "u", " spaced name "}));
    CHECK_EQ_U64(test, brands_of(NULL, NULL, 8), VENUE_OK);
    CHECK(test, memcmp(&brands, &zero, sizeof zero) == 0);
}

static void t_the_d1_brands_the_old_loader_refused_are_refused(ctest_t *test) {
    CHECK(test, brands_refused(good, good, 1));
    CHECK(test, brands_refused(good, "6D2E3F4A-5B6C-4D7E-9F80-A1B2C3D4E5F6 u n", 2));
    CHECK(test, brands_refused(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6  n", 2));
    CHECK(test, brands_refused(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u", 2));
    CHECK(test, brands_refused(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u 12345678901234567890123456789", 2));
    CHECK(test, brands_refused(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u a\xc3", 2));
}

CTEST_SUITE("club_venue_pinned",
            {"a_small_icash_map_is_read_as_the_old_loader_read_it", t_a_small_icash_map_is_read_as_the_old_loader_read_it},
            {"a_full_icash_map_is_read_as_the_old_loader_read_it", t_a_full_icash_map_is_read_as_the_old_loader_read_it},
            {"the_icash_maps_left_unset_or_refused_whole_stay_so", t_the_icash_maps_left_unset_or_refused_whole_stay_so},
            {"the_icash_lists_the_old_loader_refused_are_refused", t_the_icash_lists_the_old_loader_refused_are_refused},
            {"the_viva_config_is_read_as_the_old_loader_read_it", t_the_viva_config_is_read_as_the_old_loader_read_it},
            {"the_viva_configs_the_old_loader_refused_are_refused", t_the_viva_configs_the_old_loader_refused_are_refused},
            {"the_d1_brands_are_read_as_the_old_loader_read_them", t_the_d1_brands_are_read_as_the_old_loader_read_them},
            {"the_d1_brands_the_old_loader_refused_are_refused", t_the_d1_brands_the_old_loader_refused_are_refused})
