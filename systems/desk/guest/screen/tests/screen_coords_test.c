#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/screen/screen.h"

static void t_pins_arithmetic_width_and_zero_sizes_refused(ctest_t *test) {
    screen_point out = {0, 0};
    screen_point point = {0, 0};
    CHECK_EQ_U64(test, SCREEN_SCALE_ARITH_BITS, 64);
    CHECK_EQ_U64(test, SCREEN_MAX_BYTES, 16777216);
    CHECK_EQ_U64(test, SCREEN_HISTORY_MAX, 64);
    CHECK(test, !screen_map_point((screen_size){0, 800}, (screen_size){640, 400}, point, &out));
    CHECK(test, !screen_map_point((screen_size){1280, 0}, (screen_size){640, 400}, point, &out));
    CHECK(test, !screen_map_point((screen_size){1280, 800}, (screen_size){0, 400}, point, &out));
    CHECK(test, !screen_map_point((screen_size){1280, 800}, (screen_size){640, 0}, point, &out));
}

static void t_refuses_points_outside_scaled_frame_and_null_out(ctest_t *test) {
    screen_size guest = {1280, 800};
    screen_size scaled = {640, 400};
    screen_point out = {0, 0};
    CHECK(test, !screen_map_point(guest, scaled, (screen_point){640, 0}, &out));
    CHECK(test, !screen_map_point(guest, scaled, (screen_point){0, 400}, &out));
    CHECK(test, !screen_map_point(guest, scaled, (screen_point){UINT32_MAX, 0}, &out));
    CHECK(test, !screen_map_point(guest, scaled, (screen_point){0, UINT32_MAX}, &out));
    CHECK(test, !screen_map_point(guest, scaled, (screen_point){10, 10}, NULL));
}

static void t_identity_maps_every_corner_and_centre(ctest_t *test) {
    screen_size size = {1280, 800};
    screen_point out = {0, 0};
    CHECK(test, screen_map_point(size, size, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 0);
    CHECK(test, screen_map_point(size, size, (screen_point){1279, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1279);
    CHECK_EQ_U64(test, out.pos_y, 0);
    CHECK(test, screen_map_point(size, size, (screen_point){0, 799}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 799);
    CHECK(test, screen_map_point(size, size, (screen_point){1279, 799}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1279);
    CHECK_EQ_U64(test, out.pos_y, 799);
    CHECK(test, screen_map_point(size, size, (screen_point){640, 400}, &out));
    CHECK_EQ_U64(test, out.pos_x, 640);
    CHECK_EQ_U64(test, out.pos_y, 400);
}

static void t_one_by_one_scaled_maps_to_guest_centre(ctest_t *test) {
    screen_point out = {0, 0};
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){1, 1}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 640);
    CHECK_EQ_U64(test, out.pos_y, 400);
    CHECK(test, screen_map_point((screen_size){3, 5}, (screen_size){1, 1}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1);
    CHECK_EQ_U64(test, out.pos_y, 2);
    CHECK(test, screen_map_point((screen_size){1, 1}, (screen_size){1, 1}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 0);
}

static void t_downscale_and_upscale_round_to_nearest_pixel_centre(ctest_t *test) {
    screen_point out = {0, 0};
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){640, 400}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1);
    CHECK_EQ_U64(test, out.pos_y, 1);
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){640, 400}, (screen_point){639, 399}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1279);
    CHECK_EQ_U64(test, out.pos_y, 799);
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){2, 2}, (screen_point){0, 1}, &out));
    CHECK_EQ_U64(test, out.pos_x, 320);
    CHECK_EQ_U64(test, out.pos_y, 600);
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){2560, 1600}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 0);
    CHECK(test, screen_map_point((screen_size){1280, 800}, (screen_size){2560, 1600}, (screen_point){2559, 1599}, &out));
    CHECK_EQ_U64(test, out.pos_x, 1279);
    CHECK_EQ_U64(test, out.pos_y, 799);
}

static void t_largest_sizes_map_without_overflow(ctest_t *test) {
    screen_size max_size = {UINT32_MAX, UINT32_MAX};
    screen_point out = {0, 0};
    CHECK(test, screen_map_point(max_size, max_size, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 0);
    CHECK(test, screen_map_point(max_size, max_size, (screen_point){UINT32_MAX - 1u, UINT32_MAX - 1u}, &out));
    CHECK_EQ_U64(test, out.pos_x, UINT32_MAX - 1u);
    CHECK_EQ_U64(test, out.pos_y, UINT32_MAX - 1u);
    CHECK(test, screen_map_point(max_size, (screen_size){1, 1}, (screen_point){0, 0}, &out));
    CHECK_EQ_U64(test, out.pos_x, 2147483647u);
    CHECK_EQ_U64(test, out.pos_y, 2147483647u);
    CHECK(test, screen_map_point((screen_size){1, 1}, max_size, (screen_point){UINT32_MAX - 1u, UINT32_MAX - 1u}, &out));
    CHECK_EQ_U64(test, out.pos_x, 0);
    CHECK_EQ_U64(test, out.pos_y, 0);
    CHECK(test, screen_map_point((screen_size){UINT32_MAX, UINT32_MAX}, (screen_size){UINT32_MAX - 1u, 2u},
                                 (screen_point){UINT32_MAX - 2u, 1u}, &out));
    CHECK_EQ_U64(test, out.pos_x, UINT32_MAX - 1u);
    CHECK_EQ_U64(test, out.pos_y, 3221225471u);
}

CTEST_SUITE("screen_coords",
            {"pins_arithmetic_width_and_zero_sizes_refused", t_pins_arithmetic_width_and_zero_sizes_refused},
            {"refuses_points_outside_scaled_frame_and_null_out", t_refuses_points_outside_scaled_frame_and_null_out},
            {"identity_maps_every_corner_and_centre", t_identity_maps_every_corner_and_centre},
            {"one_by_one_scaled_maps_to_guest_centre", t_one_by_one_scaled_maps_to_guest_centre},
            {"downscale_and_upscale_round_to_nearest_pixel_centre",
             t_downscale_and_upscale_round_to_nearest_pixel_centre},
            {"largest_sizes_map_without_overflow", t_largest_sizes_map_without_overflow})
