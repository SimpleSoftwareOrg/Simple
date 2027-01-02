#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H

#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"

typedef struct clubd_screens_place {
    const char *name;
    uint32_t line_bytes;
    uint32_t text_bytes;
    uint16_t number;
    uint8_t kind;
    uint8_t reserved[5];
} clubd_screens_place;

static const clubd_screens_place clubd_screens_places[] = {
    {.name = "tonight", .line_bytes = 15520, .text_bytes = 15503, .number = 1, .kind = SCREENBOOK_BLOCK},
    {.name = "night_plan", .line_bytes = 9747, .text_bytes = 9727, .number = 2, .kind = SCREENBOOK_BLOCK},
    {.name = "my_shifts", .line_bytes = 9201, .text_bytes = 9182, .number = 3, .kind = SCREENBOOK_BLOCK},
    {.name = "coming", .line_bytes = 4442, .text_bytes = 4426, .number = 4, .kind = SCREENBOOK_BLOCK},
    {.name = "links", .line_bytes = 1464, .text_bytes = 1449, .number = 5, .kind = SCREENBOOK_BLOCK},
    {.name = "next_nights", .line_bytes = 2561, .text_bytes = 2540, .number = 6, .kind = SCREENBOOK_BLOCK},
    {.name = "earlier_nights", .line_bytes = 2670, .text_bytes = 2646, .number = 7, .kind = SCREENBOOK_BLOCK},
    {.name = "month", .line_bytes = 5028, .text_bytes = 5013, .number = 8, .kind = SCREENBOOK_BLOCK},
    {.name = "next_shift", .line_bytes = 5117, .text_bytes = 5097, .number = 9, .kind = SCREENBOOK_BLOCK},
    {.name = "waits", .line_bytes = 2280, .text_bytes = 2264, .number = 10, .kind = SCREENBOOK_BLOCK},
    {.name = "categories", .line_bytes = 1601, .text_bytes = 1580, .number = 21, .kind = SCREENBOOK_BLOCK},
    {.name = "products", .line_bytes = 3379, .text_bytes = 3360, .number = 22, .kind = SCREENBOOK_BLOCK},
    {.name = "product", .line_bytes = 7380, .text_bytes = 7362, .number = 23, .kind = SCREENBOOK_BLOCK},
    {.name = "till_changes", .line_bytes = 9215, .text_bytes = 9192, .number = 24, .kind = SCREENBOOK_BLOCK},
    {.name = "articles", .line_bytes = 1877, .text_bytes = 1858, .number = 25, .kind = SCREENBOOK_BLOCK},
    {.name = "must_read", .line_bytes = 2769, .text_bytes = 2749, .number = 26, .kind = SCREENBOOK_BLOCK},
    {.name = "article", .line_bytes = 8596, .text_bytes = 8578, .number = 27, .kind = SCREENBOOK_BLOCK},
    {.name = "night_money", .line_bytes = 12937, .text_bytes = 12915, .number = 41, .kind = SCREENBOOK_BLOCK},
    {.name = "night_bar", .line_bytes = 7740, .text_bytes = 7720, .number = 42, .kind = SCREENBOOK_BLOCK},
    {.name = "night_door", .line_bytes = 13884, .text_bytes = 13863, .number = 43, .kind = SCREENBOOK_BLOCK},
    {.name = "night_costs", .line_bytes = 7188, .text_bytes = 7166, .number = 44, .kind = SCREENBOOK_BLOCK},
    {.name = "night_left", .line_bytes = 10579, .text_bytes = 10558, .number = 45, .kind = SCREENBOOK_BLOCK},
    {.name = "night_tips", .line_bytes = 3102, .text_bytes = 3081, .number = 46, .kind = SCREENBOOK_BLOCK},
    {.name = "month_below", .line_bytes = 4178, .text_bytes = 4156, .number = 47, .kind = SCREENBOOK_BLOCK},
    {.name = "month_left", .line_bytes = 14598, .text_bytes = 14577, .number = 48, .kind = SCREENBOOK_BLOCK},
    {.name = "month_lines", .line_bytes = 4061, .text_bytes = 4039, .number = 49, .kind = SCREENBOOK_BLOCK},
    {.name = "month_nights", .line_bytes = 8001, .text_bytes = 7978, .number = 50, .kind = SCREENBOOK_BLOCK},
    {.name = "till_check", .line_bytes = 6233, .text_bytes = 6212, .number = 51, .kind = SCREENBOOK_BLOCK},
    {.name = "night_result", .line_bytes = 8297, .text_bytes = 8274, .number = 52, .kind = SCREENBOOK_BLOCK},
    {.name = "night_income", .line_bytes = 4810, .text_bytes = 4787, .number = 53, .kind = SCREENBOOK_BLOCK},
    {.name = "night_set_income", .line_bytes = 2003, .text_bytes = 1976, .number = 54, .kind = SCREENBOOK_BLOCK},
    {.name = "night_set_cost", .line_bytes = 4496, .text_bytes = 4471, .number = 55, .kind = SCREENBOOK_BLOCK},
    {.name = "night_set_free", .line_bytes = 1389, .text_bytes = 1364, .number = 56, .kind = SCREENBOOK_BLOCK},
    {.name = "gap_question", .line_bytes = 13725, .text_bytes = 13702, .number = 57, .kind = SCREENBOOK_BLOCK},
    {.name = "month_missing", .line_bytes = 2187, .text_bytes = 2163, .number = 58, .kind = SCREENBOOK_BLOCK},
    {.name = "gap_table", .line_bytes = 17247, .text_bytes = 17227, .number = 59, .kind = SCREENBOOK_BLOCK},
    {.name = "till_days", .line_bytes = 2990, .text_bytes = 2970, .number = 60, .kind = SCREENBOOK_BLOCK},
    {.name = "posts_waiting", .line_bytes = 10895, .text_bytes = 10871, .number = 81, .kind = SCREENBOOK_BLOCK},
    {.name = "posts_planned", .line_bytes = 6999, .text_bytes = 6975, .number = 82, .kind = SCREENBOOK_BLOCK},
    {.name = "post", .line_bytes = 26148, .text_bytes = 26133, .number = 83, .kind = SCREENBOOK_BLOCK},
    {.name = "posts_not_sent", .line_bytes = 4689, .text_bytes = 4664, .number = 84, .kind = SCREENBOOK_BLOCK},
    {.name = "post_approval", .line_bytes = 3745, .text_bytes = 3721, .number = 85, .kind = SCREENBOOK_BLOCK},
    {.name = "keys_fine", .line_bytes = 1291, .text_bytes = 1271, .number = 86, .kind = SCREENBOOK_BLOCK},
    {.name = "keys_now", .line_bytes = 5179, .text_bytes = 5160, .number = 87, .kind = SCREENBOOK_BLOCK},
    {.name = "keys_wrong", .line_bytes = 9244, .text_bytes = 9223, .number = 88, .kind = SCREENBOOK_BLOCK},
    {.name = "system_now", .line_bytes = 9112, .text_bytes = 9090, .number = 121, .kind = SCREENBOOK_BLOCK},
    {.name = "system_outside", .line_bytes = 5395, .text_bytes = 5369, .number = 122, .kind = SCREENBOOK_BLOCK},
    {.name = "system_requests", .line_bytes = 6178, .text_bytes = 6151, .number = 123, .kind = SCREENBOOK_BLOCK},
    {.name = "system_room", .line_bytes = 4514, .text_bytes = 4491, .number = 124, .kind = SCREENBOOK_BLOCK},
    {.name = "system_slowest", .line_bytes = 2899, .text_bytes = 2873, .number = 125, .kind = SCREENBOOK_BLOCK},
    {.name = "tonight", .line_bytes = 209, .text_bytes = 193, .number = 1, .kind = SCREENBOOK_PAGE},
    {.name = "night", .line_bytes = 205, .text_bytes = 191, .number = 2, .kind = SCREENBOOK_PAGE},
    {.name = "shifts", .line_bytes = 273, .text_bytes = 258, .number = 3, .kind = SCREENBOOK_PAGE},
    {.name = "nights", .line_bytes = 219, .text_bytes = 204, .number = 4, .kind = SCREENBOOK_PAGE},
    {.name = "bar", .line_bytes = 204, .text_bytes = 191, .number = 21, .kind = SCREENBOOK_PAGE},
    {.name = "group", .line_bytes = 167, .text_bytes = 152, .number = 22, .kind = SCREENBOOK_PAGE},
    {.name = "product", .line_bytes = 166, .text_bytes = 149, .number = 23, .kind = SCREENBOOK_PAGE},
    {.name = "knowhow", .line_bytes = 232, .text_bytes = 215, .number = 24, .kind = SCREENBOOK_PAGE},
    {.name = "article", .line_bytes = 165, .text_bytes = 148, .number = 25, .kind = SCREENBOOK_PAGE},
    {.name = "money_night", .line_bytes = 298, .text_bytes = 277, .number = 41, .kind = SCREENBOOK_PAGE},
    {.name = "sold_night", .line_bytes = 200, .text_bytes = 180, .number = 42, .kind = SCREENBOOK_PAGE},
    {.name = "money_month", .line_bytes = 304, .text_bytes = 283, .number = 43, .kind = SCREENBOOK_PAGE},
    {.name = "money", .line_bytes = 226, .text_bytes = 211, .number = 44, .kind = SCREENBOOK_PAGE},
    {.name = "money_gaps", .line_bytes = 298, .text_bytes = 278, .number = 45, .kind = SCREENBOOK_PAGE},
    {.name = "posts", .line_bytes = 314, .text_bytes = 299, .number = 81, .kind = SCREENBOOK_PAGE},
    {.name = "post", .line_bytes = 173, .text_bytes = 159, .number = 82, .kind = SCREENBOOK_PAGE},
    {.name = "menu", .line_bytes = 135, .text_bytes = 120, .number = 101, .kind = SCREENBOOK_PAGE},
    {.name = "system", .line_bytes = 325, .text_bytes = 308, .number = 121, .kind = SCREENBOOK_PAGE},
};

#endif
