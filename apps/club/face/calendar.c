#include "apps/club/face/looks.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

static const face_argument calendar_upcoming_arguments[] = {
    {.name = "limit", .least = 1, .most = CALENDAR_VIEW_LIMIT_MAX, .kind = FACE_ARGUMENT_NUMBER},
    {.name = "later", .least = 0, .most = 1, .kind = FACE_ARGUMENT_NUMBER},
    {.name = "past", .least = 1, .most = 1, .kind = FACE_ARGUMENT_NUMBER},
};

static const face_argument calendar_night_arguments[] = {
    {.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true},
};

const face_look club_look_calendar_upcoming = {
    .read = "calendar.upcoming",
    .thing = &calendar_view_upcoming_table,
    .arguments = calendar_upcoming_arguments,
    .argument_count = sizeof calendar_upcoming_arguments / sizeof *calendar_upcoming_arguments,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_calendar_night = {
    .read = "calendar.night",
    .thing = &calendar_view_night_table,
    .arguments = calendar_night_arguments,
    .argument_count = sizeof calendar_night_arguments / sizeof *calendar_night_arguments,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_calendar_line_up_due = {
    .read = "calendar.line_up_due",
    .thing = &calendar_view_line_up_due_table,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
