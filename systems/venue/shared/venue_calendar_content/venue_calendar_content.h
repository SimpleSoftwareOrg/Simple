#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_CONTENT_VENUE_CALENDAR_CONTENT_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_CONTENT_VENUE_CALENDAR_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    VENUE_CALENDAR_CONTENT_CAP = 64,
    VENUE_CALENDAR_CONTENT_ROWS = 512,
    VENUE_CALENDAR_CONTENT_ID_BYTES = CALENDAR_ID_BYTES,
    VENUE_CALENDAR_CONTENT_CUT_TEXTS = CALENDAR_CONTENT_CUT_MASK,
    VENUE_CALENDAR_CUT_TICKETS = CALENDAR_CUT_TICKETS,
    VENUE_CALENDAR_CUT_IMAGES = CALENDAR_CUT_IMAGES
};

typedef struct venue_calendar_content_entry {
    uint8_t event_id[VENUE_CALENDAR_CONTENT_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    char djs[CALENDAR_DJS_MAX];
    char description_en[CALENDAR_DESCRIPTION_EN_MAX];
    char description_bg[CALENDAR_DESCRIPTION_BG_MAX];
    char short_description_en[CALENDAR_SHORT_DESCRIPTION_EN_MAX];
    char short_description_bg[CALENDAR_SHORT_DESCRIPTION_BG_MAX];
    char dress_code[CALENDAR_DRESS_CODE_MAX];
    char dress_code_bg[CALENDAR_DRESS_CODE_BG_MAX];
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t tickets_count;
    uint8_t tickets_cut;
    uint8_t images_count;
    uint8_t images_cut;
    uint8_t used;
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} venue_calendar_content_entry;

typedef struct venue_calendar_content {
    venue_calendar_content_entry entries[VENUE_CALENDAR_CONTENT_ROWS];
    uint32_t n_entries;
    uint32_t n_unapplied;
} venue_calendar_content;

typedef struct venue_calendar_content_state {
    venue_calendar_content content;
} venue_calendar_content_state;

_Static_assert(sizeof(venue_calendar_content_entry) == 23720, "one content entry is 23,720 bytes");
_Static_assert(sizeof(venue_calendar_content) == 12144648, "content selector is 12,144,648 bytes");
_Static_assert(sizeof(venue_calendar_content_state) == sizeof(venue_calendar_content), "one selector, one state");

extern const ev_module venue_calendar_content_module;

__attribute__((warn_unused_result)) const venue_calendar_content_entry *venue_calendar_content_of(const venue_calendar_content *state,
                                                                                                  const uint8_t event_id[16]);
__attribute__((warn_unused_result)) size_t venue_calendar_content_djs(const venue_calendar_content *state, const uint8_t event_id[16], core_str_t *out,
                                                                      size_t cap);
__attribute__((warn_unused_result)) size_t venue_calendar_content_tickets(const venue_calendar_content *state, const uint8_t event_id[16],
                                                                          calendar_ticket_row *out, size_t cap);
__attribute__((warn_unused_result)) size_t venue_calendar_content_images(const venue_calendar_content *state, const uint8_t event_id[16],
                                                                         calendar_image_row *out, size_t cap);
__attribute__((warn_unused_result)) const calendar_image_row *venue_calendar_content_image_by_variant(const venue_calendar_content *state,
                                                                                                      const uint8_t event_id[16], const char *variant);
__attribute__((warn_unused_result)) uint16_t venue_calendar_content_cut(const venue_calendar_content *state, const uint8_t event_id[16]);

#endif
