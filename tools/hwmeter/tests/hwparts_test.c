#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwparts.h"

enum { TEST_ROUNDS = 20000, TEST_LEVELS = 5 };

static hwparts_level test_levels[TEST_LEVELS];

static uint64_t test_next(uint64_t *state) {
    *state = *state * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    return *state >> 33u;
}

static void hwparts_test_expect(ctest_t *test, const hwparts *parts, const hwparts *expected) {
    CHECK_EQ_I64(test, parts->size, expected->size);
    CHECK_EQ_I64(test, parts->ours, expected->ours);
    CHECK_EQ_I64(test, parts->others, expected->others);
    CHECK_EQ_I64(test, parts->free, expected->free);
    CHECK(test, parts->bent == expected->bent);
}

static void hwparts_test_smallest_limit(ctest_t *test) {
    static const hwparts_level levels[] = {{32000, 29000}, {4000, 3000}};
    hwparts parts;
    CHECK(test, hwparts_split(levels, 2, 1000, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){4000, 1000, 0, 3000, false});
    CHECK(test, hwparts_split(levels, 1, 1000, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){32000, 1000, 2000, 29000, false});
}

static void hwparts_test_shared_parent(ctest_t *test) {
    static const hwparts_level levels[] = {{32000, 20000}, {16000, 2000}};
    hwparts parts;
    CHECK(test, hwparts_split(levels, 2, 0, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){16000, 0, 14000, 2000, false});
}

static void hwparts_test_bent(ctest_t *test) {
    static const hwparts_level full[] = {{4000, 0}};
    static const hwparts_level half[] = {{4000, 2500}};
    hwparts parts;
    CHECK(test, hwparts_split(full, 1, 4010, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){4000, 4000, 0, 0, true});
    CHECK(test, hwparts_split(half, 1, 1600, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){4000, 1600, 0, 2400, true});
    CHECK(test, hwparts_split(half, 1, 1500, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){4000, 1500, 0, 2500, false});
}

static void hwparts_test_unknown(ctest_t *test) {
    static const hwparts unknown = {HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, false};
    static const hwparts_level no_room[] = {{4000, 3000}, {2000, HWLINE_UNKNOWN}};
    static const hwparts_level no_limit[] = {{4000, 3000}, {HWLINE_UNKNOWN, 100}};
    hwparts parts;
    CHECK(test, hwparts_split(no_room, 1, HWLINE_UNKNOWN, &parts));
    hwparts_test_expect(test, &parts, &(hwparts){4000, HWLINE_UNKNOWN, HWLINE_UNKNOWN, 3000, false});
    CHECK(test, !hwparts_split(no_room, 2, 5, &parts));
    hwparts_test_expect(test, &parts, &unknown);
    CHECK(test, !hwparts_split(no_limit, 2, 5, &parts));
    hwparts_test_expect(test, &parts, &unknown);
    CHECK(test, !hwparts_split(no_room, 0, 5, &parts));
    CHECK(test, !hwparts_split(NULL, 1, 5, &parts));
    CHECK(test, !hwparts_split(no_room, 1, 5, NULL));
}

static uint32_t hwparts_test_make_levels(uint64_t *state) {
    uint32_t count = 1u + (uint32_t)(test_next(state) % TEST_LEVELS);
    for (uint32_t index = 0; index < count; index++) {
        int64_t limit = (int64_t)(test_next(state) % 5000u);
        test_levels[index] = (hwparts_level){limit, hwparts_room(limit, (int64_t)(test_next(state) % 6000u))};
    }
    return count;
}

static bool hwparts_test_sound(const hwparts *parts, int64_t ours) {
    bool positive = parts->ours >= 0 && parts->others >= 0 && parts->free >= 0;
    return positive && parts->ours + parts->others + parts->free == parts->size && (parts->bent || parts->ours == ours);
}

static void hwparts_test_always_add_up(ctest_t *test) {
    uint64_t state = 1;
    uint32_t bent = 0;
    for (uint32_t round = 0; round < TEST_ROUNDS; round++) {
        uint32_t count = hwparts_test_make_levels(&state);
        int64_t ours = (int64_t)(test_next(&state) % 6000u);
        hwparts parts;
        CHECK(test, hwparts_split(test_levels, count, ours, &parts));
        CHECK(test, hwparts_test_sound(&parts, ours));
        bent += parts.bent ? 1u : 0u;
    }
    CHECK(test, bent > 0u && bent < TEST_ROUNDS);
}

static void hwparts_test_grown(ctest_t *test) {
    uint64_t growth = 77;
    CHECK(test, !hwparts_grown(100, 5, &growth));
    CHECK_EQ_U64(test, growth, 77);
    CHECK(test, hwparts_grown(5, 100, &growth));
    CHECK_EQ_U64(test, growth, 95);
    CHECK(test, hwparts_grown(100, 100, &growth));
    CHECK_EQ_U64(test, growth, 0);
    CHECK(test, !hwparts_grown(5, 100, NULL));
    CHECK_EQ_U64(test, hwparts_grown32(UINT32_C(4294967290), 5), 11);
    CHECK_EQ_U64(test, hwparts_grown32(5, 100), 95);
}

static void hwparts_test_room(ctest_t *test) {
    CHECK_EQ_I64(test, hwparts_room(4000, 1000), 3000);
    CHECK_EQ_I64(test, hwparts_room(4000, 4010), 0);
    CHECK_EQ_I64(test, hwparts_room(4000, HWLINE_UNKNOWN), HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, hwparts_room(HWLINE_UNKNOWN, 1000), HWLINE_UNKNOWN);
}

CTEST_SUITE(
    "hwparts",
    {"smallest_limit", hwparts_test_smallest_limit},
    {"shared_parent", hwparts_test_shared_parent},
    {"bent", hwparts_test_bent},
    {"unknown", hwparts_test_unknown},
    {"always_add_up", hwparts_test_always_add_up},
    {"grown", hwparts_test_grown},
    {"room", hwparts_test_room})
