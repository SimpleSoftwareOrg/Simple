#include "apps/club/face/pages.h"

#include "apps/club/face/mine/mine.h"
#include "apps/club/face/night/night.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { PAGES_READS = 5, PAGES_PARAMETERS = 4, PAGES_LINKS = 4 };

const club_area club_areas[CLUB_AREAS] = {
    {.page = "tonight", .icon = "home"},
    {.page = "nights", .icon = "calendarToday"},
    {.page = "shifts", .icon = "person"},
};

static const screendoc_argument pages_upcoming_asks[] = {
    {.name = "limit", .least = 1, .most = CALENDAR_VIEW_LIMIT_MAX, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "later", .least = 0, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
};
static const screendoc_argument pages_night_asks[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const screendoc_argument pages_mine_asks[] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "days", .least = 1, .most = VIEW_SHIFTS_MINE_NIGHTS, .kind = SCREENDOC_ARGUMENT_NUMBER},
};

static const screendoc_read pages_reads[PAGES_READS] = {
    {.name = "calendar.upcoming", .table = &calendar_view_upcoming_table, .says = "title", .arguments = pages_upcoming_asks, .argument_count = 2},
    {.name = "calendar.night", .table = &calendar_view_night_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "shifts.mine", .table = &view_shifts_mine_table, .says = "title", .arguments = pages_mine_asks, .argument_count = 2},
    {.name = "club.night", .table = &night_table, .says = "day_words"},
    {.name = "club.shifts", .table = &mine_table, .says = "position"},
};

static const screendoc_parameter pages_parameters[PAGES_PARAMETERS] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "days", .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "rows", .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "later", .kind = SCREENDOC_ARGUMENT_NUMBER},
};

static const char *const pages_links[PAGES_LINKS] = {"staff", "keys", "shift_sheet", "site"};

const screendoc_rules club_documents = {.reads = pages_reads, .parameters = pages_parameters, .links = pages_links, .read_count = PAGES_READS,
                                        .parameter_count = PAGES_PARAMETERS, .link_count = PAGES_LINKS, .moves = true};

const screenblock_need club_class_needs[SCREENBLOCK_CLASSES] = {
    [ROWS_CLASS_OPEN - 1] = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_STAFF - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_PAY - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_MONEY - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_GUEST - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_CONTACT - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_SPECIAL - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_ACCOUNT - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_SIGNIN - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
};

const char *const club_class_words[SCREENBLOCK_CLASSES] = {
    "this", "the team", "pay", "the money", "guests", "contacts", "notes", "accounts", "keys",
};
