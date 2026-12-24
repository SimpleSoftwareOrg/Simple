#include <string.h>

#include "ctest/ctest.h"
#include "tools/e2e/desk/desk_scene.h"
#include "tools/e2e/desk/kit/desk_scene_kit.h"

static desk_scene stage_scene;
static char stage_listing_first[DESK_SCENE_LISTING_BYTES];
static char stage_listing_second[DESK_SCENE_LISTING_BYTES];
static char stage_listing_third[DESK_SCENE_LISTING_BYTES];
static char stage_outcome_first[512];
static char stage_outcome_second[512];
static core_buf_t stage_buf_first;
static core_buf_t stage_buf_second;
static core_buf_t stage_buf_third;
static core_buf_t stage_buf_outcome_first;
static core_buf_t stage_buf_outcome_second;

static void desk_stage_init_buffers(ctest_t *test) {
    CHECK(test, core_buf_init(&stage_buf_first, stage_listing_first, sizeof stage_listing_first));
    CHECK(test, core_buf_init(&stage_buf_second, stage_listing_second, sizeof stage_listing_second));
    CHECK(test, core_buf_init(&stage_buf_third, stage_listing_third, sizeof stage_listing_third));
    CHECK(test, core_buf_init(&stage_buf_outcome_first, stage_outcome_first, sizeof stage_outcome_first));
    CHECK(test, core_buf_init(&stage_buf_outcome_second, stage_outcome_second, sizeof stage_outcome_second));
}

static void desk_stage_check_listing_b(ctest_t *test, const core_buf_t *listing) {
    CHECK(test, core_str_find(core_buf_str(listing), core_str_from_cstr("  data/events.raw\n")) != CORE_NPOS);
    CHECK(test, core_buf_len(listing) > 200u);
}

static void desk_stage_check_same_listing(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_second)) == 0);
    desk_stage_check_listing_b(test, &stage_buf_first);
}

static void desk_stage_check_seed_outcome(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_outcome_first),
                       core_buf_cstr(&stage_buf_outcome_second)) == 0);
}

static void desk_stage_check_seed_listing(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_third)) == 0);
}

static void desk_stage_check_case_determinism(ctest_t *test, uint32_t case_id) {
    desk_stage_init_buffers(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_first));
    CHECK(test, desk_scene_outcome_text(&stage_scene, &stage_buf_outcome_first));
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_second));
    desk_stage_check_same_listing(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_SECOND, case_id, &stage_buf_third));
    CHECK(test, desk_scene_outcome_text(&stage_scene, &stage_buf_outcome_second));
    desk_stage_check_seed_outcome(test);
    desk_stage_check_seed_listing(test);
}

static void desk_stage_check_local_determinism(ctest_t *test, uint32_t case_id) {
    desk_stage_init_buffers(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_first));
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_second));
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_second)) == 0);
    CHECK(test, core_str_find(core_buf_str(&stage_buf_first),
                              core_str_from_cstr("  data/events.raw\n")) != CORE_NPOS);
}

static void desk_stage_t_same_bytes_case_0(ctest_t *test) {
    desk_stage_check_case_determinism(test, 0u);
}

static void desk_stage_t_same_bytes_case_1(ctest_t *test) {
    desk_stage_check_case_determinism(test, 1u);
}

static void desk_stage_t_same_bytes_case_2(ctest_t *test) {
    desk_stage_check_case_determinism(test, 2u);
}

static void desk_stage_t_same_bytes_case_3(ctest_t *test) {
    desk_stage_check_case_determinism(test, 3u);
}

static void desk_stage_t_same_bytes_case_4(ctest_t *test) {
    desk_stage_check_case_determinism(test, 4u);
}

static void desk_stage_t_same_bytes_case_5(ctest_t *test) {
    desk_stage_check_case_determinism(test, 5u);
}

static void desk_stage_t_same_bytes_case_6(ctest_t *test) {
    desk_stage_check_case_determinism(test, 6u);
}

static void desk_stage_t_same_bytes_case_7(ctest_t *test) {
    desk_stage_check_case_determinism(test, 7u);
}

static void desk_stage_t_same_bytes_case_8(ctest_t *test) {
    desk_stage_check_case_determinism(test, 8u);
}

static void desk_stage_t_local_same_bytes_case_9(ctest_t *test) {
    desk_stage_check_local_determinism(test, 9u);
}

static void desk_stage_t_local_same_bytes_case_10(ctest_t *test) {
    desk_stage_check_local_determinism(test, 10u);
}

static void desk_stage_t_local_same_bytes_case_11(ctest_t *test) {
    desk_stage_check_local_determinism(test, 11u);
}

static void desk_stage_t_local_same_bytes_case_12(ctest_t *test) {
    desk_stage_check_local_determinism(test, 12u);
}

CTEST_SUITE("desk_same_bytes",
            {"desk_e2e_same_bytes_case_0", desk_stage_t_same_bytes_case_0},
            {"desk_e2e_same_bytes_case_1", desk_stage_t_same_bytes_case_1},
            {"desk_e2e_same_bytes_case_2", desk_stage_t_same_bytes_case_2},
            {"desk_e2e_same_bytes_case_3", desk_stage_t_same_bytes_case_3},
            {"desk_e2e_same_bytes_case_4", desk_stage_t_same_bytes_case_4},
            {"desk_e2e_same_bytes_case_5", desk_stage_t_same_bytes_case_5},
            {"desk_e2e_same_bytes_case_6", desk_stage_t_same_bytes_case_6},
            {"desk_e2e_same_bytes_case_7", desk_stage_t_same_bytes_case_7},
            {"desk_e2e_same_bytes_case_8", desk_stage_t_same_bytes_case_8},
            {"desk_e2e_local_same_bytes_case_9", desk_stage_t_local_same_bytes_case_9},
            {"desk_e2e_local_same_bytes_case_10", desk_stage_t_local_same_bytes_case_10},
            {"desk_e2e_local_same_bytes_case_11", desk_stage_t_local_same_bytes_case_11},
            {"desk_e2e_local_same_bytes_case_12", desk_stage_t_local_same_bytes_case_12})
