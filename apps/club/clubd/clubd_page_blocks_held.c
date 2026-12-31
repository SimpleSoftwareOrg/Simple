#include <stdint.h>

#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/clubd_page_blocks_desk.h"
#include "apps/club/clubd/clubd_page_switches.h"
#include "apps/club/clubd/plan/clubd_page_need.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

static clubd_page_desk held_first;
static clubd_blocks_desk held_blocks;

static void held_told(void *context, const root_page_facts *facts) {
    clubd_blocks_desk *desk = context;
    desk->plan = clubd_plan_held();
    desk->first = &held_first;
    clubd_blocks_told(desk, facts);
}

static const pageserve_asks_ops held_blocks_asks_ops = {.person = clubd_blocks_person, .begin = clubd_blocks_begin, .step = clubd_blocks_step,
    .drop = clubd_blocks_drop, .page_name = clubd_blocks_name, .slowest_read = clubd_blocks_slowest, .turn_to = clubd_blocks_turn_to};
static const pageserve_presses_ops held_presses_ops = {.begin = clubd_press_desk_begin, .step = clubd_press_desk_step, .drop = clubd_press_desk_drop};

const root_club_page clubd_blocks_page = {
    .asks = {.context = &held_blocks, .ops = &held_blocks_asks_ops, .marks = true, .places = PAGESERVE_CONNECTIONS},
    .line = &clubd_blocks_line,
    .told = held_told, .owned = clubd_blocks_owned, .need_of = clubd_page_need_of,
    .read_off = clubd_switch_off, .off_note = clubd_switch_off_note, .read_press = clubd_switch_press,
    .presses = {.context = &held_blocks.press, .ops = &held_presses_ops},
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_blocks_files,
    .file_count = CLUBD_BLOCKS_FILES,
    .files_mark = "000000000000",
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};

static bool held_check(void *context, char *problem, uint32_t capacity) {
    (void)context;
    return clubd_blocks_check(SIZE_MAX, problem, capacity);
}

static const pageserve_asks_ops held_first_asks_ops = {.person = clubd_page_person, .begin = clubd_page_begin, .step = clubd_page_step, .drop = clubd_page_drop,
    .page_name = clubd_page_name, .slowest_read = clubd_page_slowest};

const root_club_page clubd_app_page = {
    .asks = {.context = &held_first, .ops = &held_first_asks_ops},
    .told = clubd_page_told,
    .owned = clubd_page_owned,
    .need_of = clubd_page_need_of,
    .switched = &clubd_blocks_page,
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_page_files,
    .file_count = CLUBD_PAGE_FILES,
    .files_mark = "000000000000",
    .check = held_check,
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};

uint32_t clubd_blocks_reads(void) {
    return held_blocks.reads;
}

bool clubd_blocks_free(void) {
    return clubd_blocks_none(&held_blocks, CLUBD_SEAT_BLOCKS) && clubd_blocks_none(&held_blocks, CLUBD_SEAT_WAITS) &&
           clubd_blocks_none(&held_blocks, CLUBD_SEAT_FIRST);
}

bool clubd_blocks_shelf_full(void) {
    return held_blocks.shelf.full;
}

bool clubd_blocks_check(size_t room, char *problem, uint32_t capacity) {
    return clubd_blocks_check_in(clubd_screens_held(), room, problem, capacity);
}
