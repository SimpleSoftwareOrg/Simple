#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_CALENDAR_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_CALENDAR_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum { INVENTED_EVENTS_FULL = 45, INVENTED_TICKETS_FULL = 16, INVENTED_DJS_FULL = 16 };

typedef enum invented_event {
    INVENTED_EVENT_LAST = 1,
    INVENTED_EVENT_TONIGHT = 2,
    INVENTED_EVENT_NEXT_SOLD_OUT = 3,
    INVENTED_EVENT_NEXT_PLAIN = 4,
    INVENTED_EVENT_LATER = 5
} invented_event;

extern const invented_family invented_family_calendar;

__attribute__((warn_unused_result)) bool invented_calendar_fill(invented_words words, venue_calendar_calendar *calendar, venue_calendar_content *content);
__attribute__((warn_unused_result)) bool invented_calendar_coming(uint32_t coming, venue_calendar_calendar *calendar, venue_calendar_content *content);
__attribute__((warn_unused_result)) bool invented_calendar_remove(uint32_t event, venue_calendar_calendar *calendar, venue_calendar_content *content);
void invented_event_id(uint32_t event, uint8_t identity[16]);

#endif
