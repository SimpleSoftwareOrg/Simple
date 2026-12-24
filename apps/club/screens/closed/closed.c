#include "apps/club/screens/closed/closed.h"

#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

static const char looked_at[] =
    "every look at it is written down, and looking at a screen leaves no trace. Ask for it in Claude.";

static const char undecided[] = "the owners have not decided yet who may see this on a screen. In Claude it works as before.";

static const rows_closed closed_reads[] = {
    {.tool = "cases", .why = looked_at},
    {.tool = "inbox", .why = looked_at},
    {.tool = "reservations", .why = undecided},
    {.tool = "people", .why = undecided},
    {.tool = "labour", .why = undecided},
    {.tool = "bank", .why = undecided},
    {.tool = "cash", .why = undecided},
    {.tool = "books", .why = undecided},
    {.tool = "invoices", .why = undecided},
    {.tool = "monthend", .why = undecided},
    {.tool = "feedback", .why = undecided},
    {.tool = "notifications", .why = undecided},
    {.tool = "shifts", .except = "shifts.mine", .why = undecided},
};

static const rows_source screen_sources[] = {
    {.read = "shifts.mine", .table = &view_shifts_mine_table},
    {.read = "calendar.upcoming", .table = &calendar_view_upcoming_table},
};

const rows_sources club_screens_sources = {.closed = closed_reads,
                                           .sources = screen_sources,
                                           .closed_count = sizeof closed_reads / sizeof closed_reads[0],
                                           .source_count = sizeof screen_sources / sizeof screen_sources[0]};
