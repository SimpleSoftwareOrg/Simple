#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_DRAFT_FORM_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_DRAFT_FORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_route/posting_route.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    DRAFT_FORM_PART_LINK = 128,
    DRAFT_FORM_LINK_MAX = 512,
    DRAFT_FORM_TITLE_MAX = 56,
    DRAFT_FORM_DATE_MAX = 23,
    DRAFT_FORM_RULE_UNITS = 7,
    DRAFT_FORM_TEXT_MIN = DRAFT_FORM_DATE_MAX + 1 + DRAFT_FORM_TITLE_MAX,
    DRAFT_FORM_TEXT_MIN_TWO = 2 * DRAFT_FORM_TEXT_MIN + DRAFT_FORM_RULE_UNITS
};

typedef enum draft_form_status {
    DRAFT_FORM_READY = 0,
    DRAFT_FORM_NO_TIME = 1,
    DRAFT_FORM_TOO_LONG = 2,
    DRAFT_FORM_BAD_REQUEST = 3
} draft_form_status;

typedef struct draft_form_request {
    const draft_text_input *event;
    const editorial_route_form_set *form;
    const posting_zone_setting *zone;
    const editorial_channel_desc *channel;
    core_str_t link;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t is_story;
} draft_form_request;

typedef struct draft_form_aim {
    const draft_text_input *event;
    const posting_content_state *content;
    const posting_route_change *change;
    const posting_zone_setting *zone;
    const editorial_channel_desc *desc;
    uint8_t channel;
    char lang[EDITORIAL_LANG_BYTES];
} draft_form_aim;

typedef struct draft_form_room {
    char text[EDITORIAL_TEXT_MAX];
    char suffix[DRAFT_TEXT_SUFFIX_MAX];
    uint8_t image_order[DRAFT_TEXT_IMAGES_MAX];
} draft_form_room;

typedef struct draft_form_draft {
    uint8_t source_hash[EDITORIAL_HASH_BYTES];
    char images[EDITORIAL_IMAGES_BYTES];
    uint32_t units;
    uint32_t limit;
    uint16_t text_bytes;
    uint16_t used_fields;
    uint8_t dropped_parts;
    uint8_t image_count;
    uint8_t reserved[2];
} draft_form_draft;

__attribute__((warn_unused_result)) draft_form_status draft_form_build(const draft_form_request *request, draft_form_room *room, draft_form_draft *out);
__attribute__((warn_unused_result)) bool draft_form_source_hash(const draft_form_request *request, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) uint16_t draft_form_used_fields(const draft_form_request *request, uint8_t image_count);
__attribute__((warn_unused_result)) uint16_t draft_form_language_cut(uint16_t mask, bool bulgarian);
__attribute__((warn_unused_result)) uint16_t draft_form_text_min(const editorial_route_form_set *form);

__attribute__((warn_unused_result)) draft_form_status draft_form_build_for(const draft_form_aim *aim, draft_form_room *room, draft_form_draft *out);
__attribute__((warn_unused_result)) bool draft_form_source_hash_for(const draft_form_aim *aim, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) uint16_t draft_form_used_fields_for(const draft_form_aim *aim, uint8_t image_count);
void draft_form_fill(const draft_form_draft *draft, editorial_draft_wanted *wanted);
__attribute__((warn_unused_result)) draft_form_status draft_form_check_for(const draft_form_aim *aim);

#endif
