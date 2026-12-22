#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const uint32_t PC_NO_SLOT = 0xFFFFFFFFu;

void pc_bump_unapplied(posting_content_state *state);
uint64_t pc_take_order(posting_content_state *state);
bool pc_all_zero(const void *bytes, size_t count);
bool pc_valid_https_url(const char *url, size_t len, size_t max_len);
bool pc_url_matches_base(const posting_content_state *state, const char *url, size_t url_len);
bool pc_valid_variant(const char *name, size_t len);
bool pc_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
bool pc_post_hash_ok(const posting_content_post *post, const posting_content_event *event);
size_t pc_slot_variant_len(const char slot[EDITORIAL_IMAGE_NAME_BYTES]);
const calendar_image_row *pc_find_image_by_variant(const posting_content_event *event, const char *variant, size_t len);

posting_zone_setting pc_zone_setting(const editorial_rule_zone_set *zone);

uint32_t pc_find_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
uint32_t pc_find_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]);
uint32_t pc_alloc_post(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
uint32_t pc_alloc_pub(posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint32_t pc_alloc_event(posting_content_state *state, const posting_event_fact *fact);

#endif
