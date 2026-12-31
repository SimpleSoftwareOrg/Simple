#include "apps/club/clubd/clubd_page_room.h"

#include <stddef.h>
#include <string.h>

#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/clubd_page_switches.h"
#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/face/pages.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

_Static_assert(offsetof(clubd_page_room, blocks) == 0, "the page of blocks takes the room for its desk");
_Static_assert(sizeof(clubd_page_room) <= CLUBD_PAGE_ROOM_MOST, "one page room fits what the host keeps for the pages of one application");

static const pageblocks_rules room_rules = {.documents = &club_documents, .needs = &front_needs,
                                            .classes = club_class_needs, .class_words = club_class_words,
                                            .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
                                            .viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY};

static clubd_page_room *room_given(void *context, const root_page_facts *facts) {
    return root_page_room_fits(context, facts->room_bytes, sizeof(clubd_page_room), _Alignof(clubd_page_room)) ? context : NULL;
}

static void room_first_told(void *context, const root_page_facts *facts) {
    clubd_page_room *room = room_given(context, facts);
    if (room == NULL) return;
    memset(&room->blocks.press, 0, sizeof room->blocks.press);
    room->first.look = (pagelook){0};
    clubd_page_told(&room->first, facts);
}

static bool room_first_owned(void *context) {
    clubd_page_room *room = context;
    return clubd_page_owned(&room->first);
}

static pageserve_person room_first_person(void *context, core_str_t email) {
    clubd_page_room *room = context;
    return clubd_page_person(&room->first, email);
}

static bool room_first_begin(void *context, const pageserve_ask *ask) {
    clubd_page_room *room = context;
    return clubd_page_begin(&room->first, ask);
}

static pageserve_step room_first_step(void *context, core_buf_t *lines) {
    clubd_page_room *room = context;
    return clubd_page_step(&room->first, lines);
}

static void room_first_drop(void *context) {
    clubd_page_room *room = context;
    clubd_page_drop(&room->first);
}

static core_str_t room_first_name(void *context) {
    clubd_page_room *room = context;
    return clubd_page_name(&room->first);
}

static pageserve_read room_first_slowest(void *context) {
    clubd_page_room *room = context;
    return clubd_page_slowest(&room->first);
}

static void room_blocks_told(void *context, const root_page_facts *facts) {
    clubd_page_room *room = room_given(context, facts);
    if (room == NULL || clubd_screens_open(&room->screens, sizeof room->screens) == NULL) return;
    room->rules = room_rules;
    clubd_plan_open(&room->plan, &room->rules, &room->screens);
    room->first.look = (pagelook){0};
    room->blocks.plan = &room->plan;
    room->blocks.first = &room->first;
    room->blocks.kept.look = NULL;
    room->blocks.reads = 0;
    clubd_blocks_told(&room->blocks, facts);
}

static bool room_press_begin(void *context, const pageserve_press *press) {
    clubd_page_room *room = context;
    return clubd_press_desk_begin(&room->blocks.press, press);
}

static pageserve_step room_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    clubd_page_room *room = context;
    return clubd_press_desk_step(&room->blocks.press, handle, answer);
}

static void room_press_drop(void *context, const pageserve_press_handle *handle) {
    clubd_page_room *room = context;
    clubd_press_desk_drop(&room->blocks.press, handle);
}

bool clubd_page_room_under_way(void *room) {
    const clubd_page_room *held = room;
    return clubd_press_desk_under_way(&held->blocks.press);
}

static bool room_missing(char *problem, uint32_t capacity) {
    core_buf_t line;
    if (core_buf_init(&line, problem, capacity)) core_buf_put_str(&line, core_str_from_cstr("the pages have no room"));
    return false;
}

bool clubd_page_room_check(void *room, char *problem, uint32_t capacity) {
    clubd_page_room *held = room;
    if (held == NULL) return room_missing(problem, capacity);
    const char *const *off = held->screens.pages.closed;
    const uint32_t off_count = held->screens.pages.closed_count;
    const clubd_screens_room *screens = clubd_screens_open(&held->screens, sizeof held->screens);
    const bool fits = screens != NULL && clubd_blocks_check_in(&held->screens, SIZE_MAX, problem, capacity);
    clubd_pages_close(&held->screens.pages, off, off_count);
    return fits;
}

static const pageserve_asks_ops room_blocks_asks_ops = {.person = clubd_blocks_person, .begin = clubd_blocks_begin, .step = clubd_blocks_step,
    .drop = clubd_blocks_drop, .page_name = clubd_blocks_name, .slowest_read = clubd_blocks_slowest, .turn_to = clubd_blocks_turn_to};
static const pageserve_presses_ops room_presses_ops = {.begin = room_press_begin, .step = room_press_step, .drop = room_press_drop};
static const pageserve_asks_ops room_first_asks_ops = {.person = room_first_person, .begin = room_first_begin, .step = room_first_step,
    .drop = room_first_drop, .page_name = room_first_name, .slowest_read = room_first_slowest};

const root_club_page clubd_room_blocks_page = {
    .asks = {.ops = &room_blocks_asks_ops, .marks = true, .places = PAGESERVE_CONNECTIONS},
    .line = &clubd_blocks_line,
    .told = room_blocks_told, .owned = clubd_blocks_owned, .need_of = clubd_page_need_of,
    .read_off = clubd_switch_off, .off_note = clubd_switch_off_note, .read_press = clubd_switch_press,
    .presses = {.ops = &room_presses_ops},
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_blocks_files,
    .file_count = CLUBD_BLOCKS_FILES,
    .files_mark = "000000000000",
    .under_way = clubd_page_room_under_way,
    .room_bytes = sizeof(clubd_page_room),
    .room_align = _Alignof(clubd_page_room),
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};

const root_club_page clubd_room_page = {
    .asks = {.ops = &room_first_asks_ops},
    .told = room_first_told,
    .owned = room_first_owned,
    .need_of = clubd_page_need_of,
    .switched = &clubd_room_blocks_page,
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_page_files,
    .file_count = CLUBD_PAGE_FILES,
    .files_mark = "000000000000",
    .check = clubd_page_room_check,
    .under_way = clubd_page_room_under_way,
    .room_bytes = sizeof(clubd_page_room),
    .room_align = _Alignof(clubd_page_room),
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};
