#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_CALENDAR_INTERNAL_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_CALENDAR_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum {
    INVENTED_CALENDAR_EVENT_MARK = 0xE1u,
    INVENTED_CALENDAR_ID_LAST = 1u,
    INVENTED_CALENDAR_ID_TONIGHT = 2u,
    INVENTED_CALENDAR_ID_NEXT_SOLD_OUT = 3u,
    INVENTED_CALENDAR_ID_LATER = 5u,
    INVENTED_CALENDAR_FULL_DJS = 16u,
    INVENTED_CALENDAR_FULL_TICKETS = 16u
};

typedef struct invented_calendar_field {
    char *dest;
    uint32_t capacity;
    uint32_t reserved;
    const char *plain;
} invented_calendar_field;

__attribute__((warn_unused_result)) bool invented_calendar_words_valid(invented_words words);
void invented_calendar_fold_into(const ev_module *module, void *state, const ev_head *head, const void *payload);
void invented_calendar_write_event_id(uint32_t event, uint8_t identity[16]);
__attribute__((warn_unused_result)) uint32_t invented_calendar_pick_bytes(char *dest, uint32_t capacity, invented_words words, uint32_t *turn);
__attribute__((warn_unused_result)) uint16_t invented_calendar_copy_field(char *dest, uint32_t capacity, const char *plain);
__attribute__((warn_unused_result)) uint16_t invented_calendar_put_field(const invented_calendar_field *field, invented_words words, uint32_t *turn);
void invented_calendar_fill_contents(venue_calendar_content *content, invented_words words, uint32_t *turn);

#endif
