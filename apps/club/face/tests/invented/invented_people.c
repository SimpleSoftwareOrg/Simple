#include <stddef.h>

#include "apps/club/face/tests/invented/invented.h"

enum { LAST_NIGHT_ENDED_UTC = 1800007200 };

static const invented_right HEAD_BAR[] = {{.area = INVENTED_AREA_STOCK, .level = INVENTED_CHANGE},
                                          {.area = INVENTED_AREA_TILL, .level = INVENTED_CHANGE}};

static const invented_right DOOR[] = {{.area = INVENTED_AREA_GUESTS, .level = INVENTED_SEE}};

static const invented_right EVENTS[] = {{.area = INVENTED_AREA_NIGHT, .level = INVENTED_CHANGE},
                                        {.area = INVENTED_AREA_ROSTER, .level = INVENTED_CHANGE},
                                        {.area = INVENTED_AREA_STOCK, .level = INVENTED_SEE}};

static const invented_right OFFICE[] = {{.area = INVENTED_AREA_BANK, .level = INVENTED_CHANGE},
                                        {.area = INVENTED_AREA_PAY, .level = INVENTED_SEE},
                                        {.area = INVENTED_AREA_CONTACTS, .level = INVENTED_SEE},
                                        {.area = INVENTED_AREA_GUESTS, .level = INVENTED_CHANGE}};

static const invented_right ENDED[] = {
    {.area = INVENTED_AREA_NIGHT, .level = INVENTED_CHANGE, .until_utc = LAST_NIGHT_ENDED_UTC}};

const invented_person invented_people[INVENTED_ASKERS] = {
    {"owner", "Owner Example", "caller01@example.org", "caller01", "page01", NULL, 0},
    {"bar", "Bar Example", "caller02@example.org", "caller02", "page02", NULL, 0},
    {"head bar", "Head Bar Example", "caller03@example.org", "caller03", "page03", HEAD_BAR, 2},
    {"door", "Door Example", "caller04@example.org", "caller04", "page04", DOOR, 1},
    {"events", "Events Example", "caller05@example.org", "caller05", "page05", EVENTS, 3},
    {"office", "Office Example", "caller06@example.org", "caller06", "page06", OFFICE, 4},
    {"never listed", "Unlisted Example", "caller07@example.org", "caller07", "page07", NULL, 0},
    {"removed", "Removed Example", "caller08@example.org", "caller08", "page08", NULL, 0},
    {"ended", "Ended Example", "caller09@example.org", "caller09", "page09", ENDED, 1},
    {"reader", "Reader Example", NULL, "service_reader", NULL, NULL, 0},
    {"rehearsal", "Rehearsal Example", NULL, NULL, NULL, NULL, 0},
    {"no token", "Nobody Example", NULL, NULL, NULL, NULL, 0}};
