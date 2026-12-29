#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_CONTENT_SRC_VENUE_CALENDAR_CONTENT_GLUE_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_CONTENT_SRC_VENUE_CALENDAR_CONTENT_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

static const uint32_t VENUE_CALENDAR_CONTENT_MISSING = UINT32_MAX;

void venue_calendar_content_all_on_content_set(venue_calendar_content *state, const ev_head *head,
                                               const calendar_event_content_set *event, ev_bytes tail);
void venue_calendar_content_all_on_tickets_set(venue_calendar_content *state, const ev_head *head,
                                               const calendar_event_tickets_set *event, ev_bytes tail);
void venue_calendar_content_all_on_images_set(venue_calendar_content *state, const ev_head *head,
                                              const calendar_event_images_set *event, ev_bytes tail);
void venue_calendar_content_all_on_event_removed(venue_calendar_content *state, const ev_head *head,
                                                 const calendar_drop_event *event);

__attribute__((warn_unused_result)) uint32_t venue_calendar_content_find(const venue_calendar_content *state, const uint8_t event_id[16]);
__attribute__((warn_unused_result)) venue_calendar_content_entry *venue_calendar_content_slot(venue_calendar_content *state, const uint8_t event_id[16]);
void venue_calendar_content_note_unapplied(venue_calendar_content *state);

#endif
