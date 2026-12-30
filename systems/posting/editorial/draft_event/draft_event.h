#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_EVENT_DRAFT_EVENT_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_EVENT_DRAFT_EVENT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { DRAFTING_EVENT_BYTES = 23880 };

enum {
    DRAFT_EVENT_CHANGED_CORE = 1,
    DRAFT_EVENT_CHANGED_NAME = 2,
    DRAFT_EVENT_CHANGED_PAGE = 4,
    DRAFT_EVENT_CHANGED_TEXTS = 8,
    DRAFT_EVENT_CHANGED_PRICES = 16,
    DRAFT_EVENT_CHANGED_PICTURES = 32
};

typedef struct drafting_event {
    calendar_event_set core;
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t name_len;
    uint8_t slug_len;
    uint8_t has_core;
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t tickets_count;
    uint8_t tickets_cut;
    uint8_t images_count;
    uint8_t images_cut;
    uint8_t used;
    uint8_t reserved[5];
    char name[CALENDAR_TEXT_MAX];
    char slug[CALENDAR_TEXT_MAX];
    char djs[CALENDAR_DJS_MAX];
    char description_en[CALENDAR_DESCRIPTION_EN_MAX];
    char description_bg[CALENDAR_DESCRIPTION_BG_MAX];
    char short_description_en[CALENDAR_SHORT_DESCRIPTION_EN_MAX];
    char short_description_bg[CALENDAR_SHORT_DESCRIPTION_BG_MAX];
    char dress_code[CALENDAR_DRESS_CODE_MAX];
    char dress_code_bg[CALENDAR_DRESS_CODE_BG_MAX];
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} drafting_event;

typedef struct drafting_content_parts {
    const char *djs;
    const char *description_en;
    const char *description_bg;
    const char *short_description_en;
    const char *short_description_bg;
    const char *dress_code;
    const char *dress_code_bg;
} drafting_content_parts;

_Static_assert(sizeof(drafting_event) == DRAFTING_EVENT_BYTES, "drafting_event is 23,880 bytes");

__attribute__((warn_unused_result)) uint16_t drafting_event_cut_mask(const drafting_event *event);
__attribute__((warn_unused_result)) uint16_t drafting_cut_mask_for_lang(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) bool drafting_has_field_lengths(const drafting_event *event);
__attribute__((warn_unused_result)) draft_form_status drafting_build(const drafting_event *event, draft_form_aim aim, draft_form_room *room,
                                                                     draft_form_draft *draft);
__attribute__((warn_unused_result)) uint16_t drafting_used_fields(const drafting_event *event, draft_form_aim aim, uint8_t image_count);
__attribute__((warn_unused_result)) uint16_t drafting_shown_cuts(const drafting_event *event, draft_form_aim aim, uint8_t image_count,
                                                                 const uint16_t *stored_fields);
__attribute__((warn_unused_result)) uint16_t drafting_known_cut_mask(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) uint16_t drafting_known_used_fields(const drafting_event *event, draft_form_aim aim, uint8_t image_count,
                                                                        uint8_t *has_used);
__attribute__((warn_unused_result)) bool drafting_source_hash(const drafting_event *event, draft_form_aim aim, uint8_t out[EDITORIAL_HASH_BYTES]);

__attribute__((warn_unused_result)) bool drafting_split_content(const calendar_event_content_set *event, ev_bytes tail, drafting_content_parts *parts);
__attribute__((warn_unused_result)) bool drafting_valid_core(const calendar_event_set *event);
__attribute__((warn_unused_result)) bool drafting_valid_short_text(const calendar_put_name *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_content(const calendar_event_content_set *event, ev_bytes tail, drafting_content_parts *parts);
__attribute__((warn_unused_result)) bool drafting_valid_tickets(const calendar_event_tickets_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_images(const calendar_event_images_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_apply_core(drafting_event *target, const calendar_event_set *event);
__attribute__((warn_unused_result)) bool drafting_apply_name(drafting_event *target, const calendar_put_name *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_apply_slug(drafting_event *target, const calendar_put_name *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_apply_content(drafting_event *target, const calendar_event_content_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_apply_tickets(drafting_event *target, const calendar_event_tickets_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_apply_images(drafting_event *target, const calendar_event_images_set *event, ev_bytes tail);

__attribute__((warn_unused_result)) uint64_t draft_event_digest(const drafting_event *event, posting_event_fact_kind kind);
__attribute__((warn_unused_result)) uint8_t draft_event_changed_bit(posting_event_fact_kind kind);

#endif
