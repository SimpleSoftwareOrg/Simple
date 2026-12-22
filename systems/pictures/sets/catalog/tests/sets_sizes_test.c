#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

static const sets_size sizes_wanted[] = {
    {1, 2778, 1561, "landscape-text"},
    {2, 2778, 1561, "notext"},
    {3, 1080, 1350, "portrait"},
    {4, 1080, 1080, "square"},
    {5, 1200, 900, "google"},
    {6, 1080, 1920, "story"},
    {7, 640, 960, "banner"},
    {8, 640, 100, "banner-wide"},
    {9, 1080, 1920, ""},
    {10, 1640, 720, ""},
};

static void t_every_size_has_its_pixels_and_website_name(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof sizes_wanted / sizeof sizes_wanted[0], 10);
    CHECK_EQ_U64(test, SETS_SIZES, 10);
    for (uint32_t index = 0; index < 10; index++) {
        CHECK_EQ_U64(test, sets_sizes[index].size, sizes_wanted[index].size);
        CHECK_EQ_U64(test, sets_sizes[index].width, sizes_wanted[index].width);
        CHECK_EQ_U64(test, sets_sizes[index].height, sizes_wanted[index].height);
        CHECK_EQ_STR(test, sets_sizes[index].website, sizes_wanted[index].website);
    }
}

static void t_every_size_name_has_its_number(ctest_t *test) {
    CHECK_EQ_U64(test, SETS_SIZE_NONE, 0);
    CHECK_EQ_U64(test, SETS_SIZE_LANDSCAPE, 1);
    CHECK_EQ_U64(test, SETS_SIZE_LANDSCAPE_CLEAN, 2);
    CHECK_EQ_U64(test, SETS_SIZE_PORTRAIT, 3);
    CHECK_EQ_U64(test, SETS_SIZE_SQUARE, 4);
    CHECK_EQ_U64(test, SETS_SIZE_GOOGLE, 5);
    CHECK_EQ_U64(test, SETS_SIZE_STORY, 6);
    CHECK_EQ_U64(test, SETS_SIZE_BANNER, 7);
    CHECK_EQ_U64(test, SETS_SIZE_BANNER_WIDE, 8);
    CHECK_EQ_U64(test, SETS_SIZE_TALL, 9);
    CHECK_EQ_U64(test, SETS_SIZE_COVER, 10);
}

static void t_the_codes_keep_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, SETS_SUBJECT_NIGHT, 1);
    CHECK_EQ_U64(test, SETS_SUBJECT_WEEK, 2);
    CHECK_EQ_U64(test, SETS_SUBJECT_MONTH, 3);
    CHECK_EQ_U64(test, SETS_SOURCE_OWN, 1);
    CHECK_EQ_U64(test, SETS_SOURCE_MADE, 2);
    CHECK_EQ_U64(test, SETS_PICTURE_MAX, 1000000);
    CHECK_EQ_U64(test, SETS_SMALL_MAX, 40000);
    CHECK_EQ_U64(test, SETS_NOTE_MAX, 1120);
    CHECK_EQ_U64(test, SETS_OK_SETS_MAX, 64);
    CHECK_EQ_U64(test, SETS_OK_SIZES_MAX, 8);
    CHECK_EQ_U64(test, SETS_OK_HASHES_BYTES, 256);
}

CTEST_SUITE("sets_sizes",
            {"every_size_has_its_pixels_and_website_name", t_every_size_has_its_pixels_and_website_name},
            {"every_size_name_has_its_number", t_every_size_name_has_its_number},
            {"the_codes_keep_their_values", t_the_codes_keep_their_values})
