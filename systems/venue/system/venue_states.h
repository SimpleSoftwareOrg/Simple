#ifndef SYSTEMS_VENUE_SYSTEM_VENUE_STATES_H
#define SYSTEMS_VENUE_SYSTEM_VENUE_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/feedback/requests/requests.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"

typedef struct venue_states {
    venue_calendar_state shared_calendar;
    venue_calendar_content_state shared_calendar_content;
    venue_people_state shared_people;
    venue_money_state shared_money;
    call_state calendar_call;
    declare_state calendar_declare;
    shifts_state shifts;
    contracts_state contracts;
    labourwatch_state labourwatch;
    call_state staff_call;
    declare_state staff_declare;
    requests_state requests;
    call_state feedback_call;
    declare_state feedback_declare;
    people_state people;
    call_state people_call;
    declare_state people_declare;
    resv_state resv;
    call_state resv_call;
    declare_state resv_declare;
} venue_states;

extern venue_states venue_memory;

#endif
