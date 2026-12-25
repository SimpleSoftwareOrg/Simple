#include "apps/club/face/screens_blocks.h"

#include <stddef.h>

static const char *const screens_blocks_tonight_pages[] = {"tonight"};

static const char *const screens_blocks_night_plan_pages[] = {"night"};

static const char *const screens_blocks_my_shifts_days[] = {"7", "14", "31"};
static const screenblock_setting screens_blocks_my_shifts_settings[] = {
    {.key = "days", .title = "How far ahead", .counting_word = "nights", .first = "14",
     .choices = screens_blocks_my_shifts_days, .choice_count = 3, .kind = SCREENBLOCK_CHOICE},
};
static const char *const screens_blocks_my_shifts_pages[] = {"tonight", "shifts"};

static const char *const screens_blocks_coming_later[] = {"0", "1"};
static const screenblock_setting screens_blocks_coming_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "nights", .first = "5",
     .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
    {.key = "later", .title = "Begin after", .counting_word = "nights", .first = "0",
     .choices = screens_blocks_coming_later, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
};
static const char *const screens_blocks_coming_pages[] = {"tonight", "nights"};

static const char *const screens_blocks_links_pages[] = {"tonight", "menu"};

static const screenblock_row screens_blocks_rows[] = {
    {.name = "tonight", .title = "Tonight's event",
     .says = "Tonight's event, with your shift, tickets and line-up.",
     .number = 1, .since = 1, .reads = 3, .self_titled = false, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 45, .kept = 5184, .drawn = 165}, .needs_place = "",
     .pages = screens_blocks_tonight_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "night_plan", .title = "Events",
     .says = "The events of one night, with your shift, tickets and line-up.",
     .number = 2, .since = 2, .reads = 2, .self_titled = false, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 45, .kept = 5696, .drawn = 175}, .needs_place = "night",
     .pages = screens_blocks_night_plan_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "my_shifts", .title = "Your next shifts",
     .says = "When and where you work next.",
     .number = 3, .since = 3, .reads = 1, .self_titled = false, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 30, .kept = 4032, .drawn = 70}, .needs_place = "",
     .pages = screens_blocks_my_shifts_pages, .page_count = 2, .settings = screens_blocks_my_shifts_settings, .setting_count = 1},
    {.name = "coming", .title = "Coming nights",
     .says = "The next nights with an event.",
     .number = 4, .since = 4, .reads = 1, .self_titled = false, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1664, .drawn = 30}, .needs_place = "",
     .pages = screens_blocks_coming_pages, .page_count = 2, .settings = screens_blocks_coming_settings, .setting_count = 2},
    {.name = "links", .title = "Other pages",
     .says = "Buttons to the club's other pages.",
     .number = 5, .since = 5, .reads = 0, .self_titled = false, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 1344, .drawn = 10}, .needs_place = "",
     .pages = screens_blocks_links_pages, .page_count = 2, .settings = NULL, .setting_count = 0},
};

static const screenblock_page screens_blocks_pages[] = {
    {.name = "tonight", .title = "Tonight", .since = 1, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order tonight my_shifts coming links\nset coming later 1"},
    {.name = "night", .title = "One night", .since = 2, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order night_plan"},
    {.name = "shifts", .title = "My shifts", .since = 3, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order my_shifts\nset my_shifts days 31"},
    {.name = "nights", .title = "Nights", .since = 4, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order coming\nset coming rows 40"},
    {.name = "menu", .title = "More", .since = 5, .most = 40,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order links"},
};

const screenblock_table screens_blocks = {
    .rows = screens_blocks_rows,
    .row_count = 5,
    .pages = screens_blocks_pages,
    .page_count = 5,
    .most = {.parts = 480, .kept = 24576, .drawn = 380},
};
