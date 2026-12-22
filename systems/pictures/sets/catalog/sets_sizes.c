#include "systems/pictures/sets/catalog/sets_catalog.h"

const sets_size sets_sizes[SETS_SIZES] = {
    {.size = SETS_SIZE_LANDSCAPE, .width = 2778, .height = 1561, .website = "landscape-text"},
    {.size = SETS_SIZE_LANDSCAPE_CLEAN, .width = 2778, .height = 1561, .website = "notext"},
    {.size = SETS_SIZE_PORTRAIT, .width = 1080, .height = 1350, .website = "portrait"},
    {.size = SETS_SIZE_SQUARE, .width = 1080, .height = 1080, .website = "square"},
    {.size = SETS_SIZE_GOOGLE, .width = 1200, .height = 900, .website = "google"},
    {.size = SETS_SIZE_STORY, .width = 1080, .height = 1920, .website = "story"},
    {.size = SETS_SIZE_BANNER, .width = 640, .height = 960, .website = "banner"},
    {.size = SETS_SIZE_BANNER_WIDE, .width = 640, .height = 100, .website = "banner-wide"},
    {.size = SETS_SIZE_TALL, .width = 1080, .height = 1920, .website = ""},
    {.size = SETS_SIZE_COVER, .width = 1640, .height = 720, .website = ""},
};
