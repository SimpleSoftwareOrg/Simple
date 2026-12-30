#include "systems/venue/feedback/requests/requests.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "tools/fill/fill_tables.h"

static uint32_t used_contents(const void *state) {
    const venue_calendar_content *content = state;
    uint32_t used = 0;
    for (uint32_t place = 0; place < VENUE_CALENDAR_CONTENT_ROWS; place++) used += content->entries[place].used != 0 ? 1u : 0u;
    return used;
}

static const fill_table tables[] = {
    {"venue", "venue.people", "person", sizeof(venue_people_people), offsetof(venue_people_people, person),
     sizeof(((const venue_people_people *)0)->person[0]), sizeof(((const venue_people_people *)0)->person), FILL_PLACES, NULL},
    {"venue", "venue.calendar", "events", sizeof(venue_calendar_calendar), offsetof(venue_calendar_calendar, events),
     sizeof(((const venue_calendar_calendar *)0)->events[0]), sizeof(((const venue_calendar_calendar *)0)->events), FILL_PLACES, NULL},
    {"venue", "venue.calendar", "series", sizeof(venue_calendar_calendar), offsetof(venue_calendar_calendar, series),
     sizeof(((const venue_calendar_calendar *)0)->series[0]), sizeof(((const venue_calendar_calendar *)0)->series), FILL_PLACES, NULL},
    {"venue", "venue.calendar", "brands", sizeof(venue_calendar_calendar), offsetof(venue_calendar_calendar, brands),
     sizeof(((const venue_calendar_calendar *)0)->brands[0]), sizeof(((const venue_calendar_calendar *)0)->brands), FILL_PLACES, NULL},
    {.system = "venue", .state = "venue.calendar_content", .table = "entries", .state_bytes = sizeof(venue_calendar_content),
     .room = VENUE_CALENDAR_CONTENT_ROWS, .kind = FILL_COUNTED, .count = used_contents},
    {"venue", "reservations.book", "records", sizeof(resv_book), offsetof(resv_book, records),
     sizeof(((const resv_book *)0)->records[0]), sizeof(((const resv_book *)0)->records), FILL_PLACES, NULL},
    {"venue", "reservations.book", "entries", sizeof(resv_book), offsetof(resv_book, entries),
     sizeof(((const resv_book *)0)->entries[0]), sizeof(((const resv_book *)0)->entries), FILL_PLACES, NULL},
    {"venue", "reservations.book", "used", sizeof(resv_book), offsetof(resv_book, used),
     sizeof(((const resv_book *)0)->used), sizeof(((const resv_book *)0)->pool), FILL_NUMBER, NULL},
    {"venue", "staff.roster", "position", sizeof(shifts_roster), offsetof(shifts_roster, position),
     sizeof(((const shifts_roster *)0)->position[0]), sizeof(((const shifts_roster *)0)->position), FILL_PLACES, NULL},
    {"venue", "staff.roster", "series", sizeof(shifts_roster), offsetof(shifts_roster, series),
     sizeof(((const shifts_roster *)0)->series[0]), sizeof(((const shifts_roster *)0)->series), FILL_PLACES, NULL},
    {"venue", "staff.roster", "event", sizeof(shifts_roster), offsetof(shifts_roster, event),
     sizeof(((const shifts_roster *)0)->event[0]), sizeof(((const shifts_roster *)0)->event), FILL_PLACES, NULL},
    {"venue", "staff.roster", "note", sizeof(shifts_roster), offsetof(shifts_roster, note),
     sizeof(((const shifts_roster *)0)->note[0]), sizeof(((const shifts_roster *)0)->note), FILL_PLACES, NULL},
    {"venue", "staff.roster", "time", sizeof(shifts_roster), offsetof(shifts_roster, time),
     sizeof(((const shifts_roster *)0)->time[0]), sizeof(((const shifts_roster *)0)->time), FILL_PLACES, NULL},
    {"venue", "staff.contracts", "contract", sizeof(contracts_book), offsetof(contracts_book, contract),
     sizeof(((const contracts_book *)0)->contract[0]), sizeof(((const contracts_book *)0)->contract), FILL_PLACES, NULL},
    {"venue", "staff.contracts", "row", sizeof(contracts_book), offsetof(contracts_book, row),
     sizeof(((const contracts_book *)0)->row[0]), sizeof(((const contracts_book *)0)->row), FILL_PLACES, NULL},
    {"venue", "feedback.book", "request", sizeof(requests_book), offsetof(requests_book, request),
     sizeof(((const requests_book *)0)->request[0]), sizeof(((const requests_book *)0)->request), FILL_PLACES, NULL},
    {"venue", "feedback.book", "comment", sizeof(requests_book), offsetof(requests_book, comment),
     sizeof(((const requests_book *)0)->comment[0]), sizeof(((const requests_book *)0)->comment), FILL_PLACES, NULL},
    {"venue", "feedback.book", "change", sizeof(requests_book), offsetof(requests_book, change),
     sizeof(((const requests_book *)0)->change[0]), sizeof(((const requests_book *)0)->change), FILL_PLACES, NULL},
    {"venue", "feedback.book", "body_used", sizeof(requests_book), offsetof(requests_book, body_used),
     sizeof(((const requests_book *)0)->body_used), sizeof(((const requests_book *)0)->body_pool), FILL_NUMBER, NULL},
    {"venue", "feedback.book", "comment_used", sizeof(requests_book), offsetof(requests_book, comment_used),
     sizeof(((const requests_book *)0)->comment_used), sizeof(((const requests_book *)0)->comment_pool), FILL_NUMBER, NULL},
    {"venue", "venue.money", "night", sizeof(venue_money_money), offsetof(venue_money_money, night),
     sizeof(((const venue_money_money *)0)->night[0]), sizeof(((const venue_money_money *)0)->night), FILL_PLACES, NULL},
    {"venue", "staff.contracts", "approval", sizeof(contracts_book), offsetof(contracts_book, approval),
     sizeof(((const contracts_book *)0)->approval[0]), sizeof(((const contracts_book *)0)->approval), FILL_PLACES, NULL},
    {"venue", "staff.labourwatch_raises", "raised", sizeof(labourwatch_raises), offsetof(labourwatch_raises, raised),
     sizeof(((const labourwatch_raises *)0)->raised[0]), sizeof(((const labourwatch_raises *)0)->raised), FILL_PLACES, NULL},
};

const fill_list fill_venue = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
