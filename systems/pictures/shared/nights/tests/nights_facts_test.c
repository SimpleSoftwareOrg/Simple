#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

static void facts_night(uint32_t night, int64_t start_s, const char *name, const char *lineup) {
    nights_bench_set(night, start_s, start_s + 21600);
    nights_bench_name(night, name);
    size_t length = strlen(lineup);
    nights_bench_lineup(night, lineup, length & UINT32_MAX);
}

static bool facts_of(int64_t start_s, const char *name, const char *lineup, uint8_t *out) {
    nights_bench_open();
    facts_night(1, start_s, name, lineup);
    return nights_bench_hash(1, out);
}

static void t_the_facts_hash_has_a_pinned_value(ctest_t *test) {
    static const uint8_t expected[NIGHTS_HASH_BYTES] = {0x1d, 0x1a, 0x22, 0xa1, 0x99, 0x03, 0x58, 0x7c, 0x27, 0xb4, 0xdb, 0x74, 0x76, 0x8f, 0x35, 0x90,
                                                      0x02, 0xed, 0xe3, 0x3f, 0x1d, 0xc9, 0xcb, 0x07, 0xe2, 0x3f, 0x96, 0x42, 0xea, 0x20, 0x4f, 0x8a};
    uint8_t facts[NIGHTS_HASH_BYTES];
    CHECK(test, facts_of(1700000000, "Night", "Ada", facts));
    CHECK(test, memcmp(facts, expected, sizeof facts) == 0);
}

static void t_the_same_facts_in_another_order_give_the_same_hash(ctest_t *test) {
    uint8_t first[NIGHTS_HASH_BYTES];
    uint8_t second[NIGHTS_HASH_BYTES];
    CHECK(test, facts_of(1700000000, "Night", "Ada", first));
    nights_bench_open();
    nights_bench_lineup(1, "Ada", 3);
    nights_bench_name(1, "Night");
    nights_bench_set(1, 1700000000, 1700021600);
    CHECK(test, nights_bench_hash(1, second));
    CHECK(test, memcmp(first, second, sizeof first) == 0);
}

static void t_one_changed_byte_in_each_field_changes_the_hash(ctest_t *test) {
    uint8_t base[NIGHTS_HASH_BYTES];
    uint8_t other[NIGHTS_HASH_BYTES];
    CHECK(test, facts_of(1700000000, "Night", "Ada", base));
    CHECK(test, facts_of(1700000001, "Night", "Ada", other) && memcmp(base, other, sizeof base) != 0);
    CHECK(test, facts_of(1700000000, "Nighu", "Ada", other) && memcmp(base, other, sizeof base) != 0);
    CHECK(test, facts_of(1700000000, "Night", "Adb", other) && memcmp(base, other, sizeof base) != 0);
    CHECK(test, facts_of(1700000000, "NightA", "da", other) && memcmp(base, other, sizeof base) != 0);
}

static void t_the_end_and_the_brand_are_not_in_the_hash(ctest_t *test) {
    uint8_t base[NIGHTS_HASH_BYTES];
    uint8_t other[NIGHTS_HASH_BYTES];
    calendar_event_set event = {.start_utc = 1700000000, .end_utc = 1700050000, .brand = 2, .status = 1};
    CHECK(test, facts_of(1700000000, "Night", "Ada", base));
    nights_bench_id(1, event.event_id);
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    CHECK(test, nights_bench_hash(1, other) && memcmp(base, other, sizeof base) == 0);
}

static void t_a_night_without_its_event_has_no_facts(ctest_t *test) {
    uint8_t facts[NIGHTS_HASH_BYTES];
    nights_bench_open();
    nights_bench_name(1, "Night");
    CHECK(test, !nights_bench_hash(1, facts));
    CHECK(test, !nights_facts(NULL, facts));
}

static uint32_t facts_walk(int64_t from_s, int64_t to_s, uint32_t *seen) {
    uint32_t count = 0;
    const nights_night *night = nights_next(nights_bench_book(), from_s, to_s, NULL);
    while (night != NULL && count < 8) {
        memcpy(&seen[count], night->event_id, sizeof seen[count]);
        count++;
        night = nights_next(nights_bench_book(), from_s, to_s, night);
    }
    return count;
}

static void t_nights_come_in_order_of_start_then_id(ctest_t *test) {
    uint32_t seen[8];
    nights_bench_open();
    nights_bench_set(3, 2000, 3000);
    nights_bench_set(2, 1000, 3000);
    nights_bench_set(1, 2000, 3000);
    nights_bench_set(4, 4000, 5000);
    nights_bench_name(5, "bare");
    CHECK_EQ_U64(test, facts_walk(0, 4000, seen), 3);
    CHECK(test, seen[0] == 2 && seen[1] == 1 && seen[2] == 3);
    CHECK_EQ_U64(test, facts_walk(2000, 4001, seen), 3);
    CHECK(test, seen[0] == 1 && seen[1] == 3 && seen[2] == 4);
}

CTEST_SUITE("nights_facts",
            {"the_facts_hash_has_a_pinned_value", t_the_facts_hash_has_a_pinned_value},
            {"the_same_facts_in_another_order_give_the_same_hash", t_the_same_facts_in_another_order_give_the_same_hash},
            {"one_changed_byte_in_each_field_changes_the_hash", t_one_changed_byte_in_each_field_changes_the_hash},
            {"the_end_and_the_brand_are_not_in_the_hash", t_the_end_and_the_brand_are_not_in_the_hash},
            {"a_night_without_its_event_has_no_facts", t_a_night_without_its_event_has_no_facts},
            {"nights_come_in_order_of_start_then_id", t_nights_come_in_order_of_start_then_id})
