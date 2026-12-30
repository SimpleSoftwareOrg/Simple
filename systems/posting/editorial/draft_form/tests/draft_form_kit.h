#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_TESTS_DRAFT_FORM_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_TESTS_DRAFT_FORM_KIT_H

#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

typedef struct draft_form_kit {
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
    draft_text_input event;
    editorial_route_form_set form;
    posting_zone_setting zone;
    editorial_channel_desc channel;
    draft_form_request request;
    draft_form_room room;
    draft_form_draft draft;
} draft_form_kit;

typedef struct draft_form_kit_ticket {
    const char *name_en;
    const char *name_bg;
    int64_t price;
    uint8_t per_couple;
} draft_form_kit_ticket;

typedef struct draft_form_kit_when {
    int32_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
} draft_form_kit_when;

extern draft_form_kit draft_form_kit_now;

__attribute__((warn_unused_result)) int64_t draft_form_kit_utc(draft_form_kit_when when);
__attribute__((warn_unused_result)) draft_text_slice draft_form_kit_slice(const char *text, size_t cap);
void draft_form_kit_ticket_add(const draft_form_kit_ticket *ticket);
void draft_form_kit_image_add(const char *name, uint16_t order);
void draft_form_kit_variant_add(const char *name);
void draft_form_kit_open(uint8_t parts);
void draft_form_kit_two_languages(const char *first, const char *second);
void draft_form_kit_channel(uint8_t service, uint32_t text_max, uint32_t caption_max);
__attribute__((warn_unused_result)) draft_form_status draft_form_kit_build(void);

#endif
