#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/treerows/tests/treerows_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SETS = 1000, SEED = 1120, MODES = 5, TEXTS = 200, FILES_MOST = 120, CHANGES_MOST = 60, GONE_LEAST = 1000 };

static kit_tree g_tree;
static kit_base g_old;
static kit_base g_new;
static treerows_overlay g_overlay;

static uint32_t below(simrng_t *random, uint32_t limit) {
    return simrng_below(random, limit) & UINT32_MAX;
}

static uint32_t change(simrng_t *random) {
    uint32_t number = below(random, KIT_PATHS);
    treerows_row row = treerows_kit_row((treerows_mode)below(random, MODES), below(random, TEXTS) & UINT8_MAX);
    if (row.mode != TREEROWS_GONE && kit_clashes(&g_tree, number)) return KIT_PATHS;
    g_tree.rows[number] = row;
    return number;
}

static uint32_t random_overlay(simrng_t *random) {
    uint32_t gone = 0;
    uint32_t count = below(random, CHANGES_MOST);
    memset(&g_overlay, 0, sizeof g_overlay);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t number = change(random);
        if (number == KIT_PATHS) continue;
        if (treerows_set(&g_overlay, kit_path(number), &g_tree.rows[number]) != TREEROWS_SET) return 0;
    }
    for (uint32_t index = 0; index < g_overlay.count; index++) gone += g_overlay.rows[index].mode == TREEROWS_GONE ? 1u : 0u;
    return gone;
}

static bool random_base(simrng_t *random) {
    uint32_t count = below(random, FILES_MOST);
    memset(&g_tree, 0, sizeof g_tree);
    for (uint32_t index = 0; index < count; index++) (void)change(random);
    return kit_make(&g_tree, &g_old);
}

static bool same_digest(const treerows_view *left, const treerows_view *right) {
    uint8_t first[TREEROWS_DIGEST_BYTES];
    uint8_t second[TREEROWS_DIGEST_BYTES];
    return treerows_digest(left, first) && treerows_digest(right, second) && memcmp(first, second, sizeof first) == 0;
}

static void both_ways_agree(ctest_t *test) {
    treerows_view changed = {g_old.base, &g_overlay};
    treerows_view fresh = {g_new.base, NULL};
    CHECK(test, treerows_view_sound(&changed));
    CHECK(test, treerows_base_sound(&fresh.base));
    CHECK(test, same_digest(&changed, &fresh));
    CHECK(test, kit_view_is(&changed, &g_tree));
}

static void t_the_digest_does_not_depend_on_the_way(ctest_t *test) {
    simrng_t random;
    uint32_t gone = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < SETS; index++) {
        CHECK(test, random_base(&random));
        gone += random_overlay(&random);
        CHECK(test, kit_make(&g_tree, &g_new));
        both_ways_agree(test);
    }
    CHECK(test, gone >= GONE_LEAST);
}

static bool make_three(void) {
    treerows_row first = treerows_kit_row(TREEROWS_REPOSITORY, 4);
    treerows_row second = treerows_kit_row(TREEROWS_EXECUTABLE, 5);
    treerows_row third = treerows_kit_row(TREEROWS_LINK, 6);
    second.size = 513;
    third.size = 7;
    memset(&g_old, 0, sizeof g_old);
    return treerows_kit_add(&g_old, core_str_from_cstr("a"), &first) && treerows_kit_add(&g_old, core_str_from_cstr("b/c"), &second) &&
           treerows_kit_add(&g_old, core_str_from_cstr("b/\xff"), &third) && treerows_base_sound(&g_old.base);
}

static void t_the_digest_stays_the_same_for_ever(ctest_t *test) {
    static const uint8_t three[TREEROWS_DIGEST_BYTES] = {
        0x8e, 0x47, 0x79, 0x7d, 0x42, 0x7b, 0x61, 0xc3, 0xe4, 0xd2, 0x79, 0xdf, 0x33, 0x0c, 0x94, 0x9a,
        0x25, 0x3b, 0x12, 0xc2, 0xb0, 0x3d, 0x57, 0x1d, 0x9d, 0xa7, 0x90, 0xcc, 0x24, 0x62, 0x08, 0x76};
    static const uint8_t nothing[TREEROWS_DIGEST_BYTES] = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55};
    treerows_view view = {.overlay = NULL};
    uint8_t digest[TREEROWS_DIGEST_BYTES] = {0};
    CHECK(test, treerows_digest(&view, digest));
    CHECK(test, memcmp(digest, nothing, sizeof digest) == 0);
    CHECK(test, make_three());
    view.base = g_old.base;
    CHECK(test, treerows_digest(&view, digest));
    CHECK(test, memcmp(digest, three, sizeof digest) == 0);
}

CTEST_SUITE("treerows_digest",
            {"the_digest_does_not_depend_on_the_way", t_the_digest_does_not_depend_on_the_way},
            {"the_digest_stays_the_same_for_ever", t_the_digest_stays_the_same_for_ever})
