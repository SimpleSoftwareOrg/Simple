#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const uint32_t PC_NO_SLOT = 0xFFFFFFFFu;

void pc_bump_unapplied(posting_content_state *state);
__attribute__((warn_unused_result)) uint64_t pc_take_order(posting_content_state *state);
__attribute__((warn_unused_result)) bool pc_all_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool pc_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) posting_send_facts pc_facts_of(const posting_content_state *state, uint8_t channel);
__attribute__((warn_unused_result)) bool pc_past_start(const posting_content_state *state, const posting_content_post *post,
                                                       const posting_content_approval *found, int64_t due_utc);
void pc_check_approval(const posting_content_state *state, const posting_content_post *post,
                       posting_content_approval *dest);
__attribute__((warn_unused_result)) bool pc_take_approval(posting_content_state *state, uint32_t slot, const uint8_t hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool pc_channel_has(const posting_content_state *state, uint8_t channel, uint16_t flag);
void pc_note_changes(posting_content_state *state, int64_t time_us);
void pc_keep_hash(posting_content_state *state, uint32_t slot);
void pc_keep_hashes_of_event(posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
void pc_keep_hashes_of_channel(posting_content_state *state, uint8_t channel);
void pc_keep_hashes_without_event(posting_content_state *state);
__attribute__((warn_unused_result)) int64_t pc_seconds_of(int64_t time_us);
void pc_note_pictures(posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES], int64_t time_us);
void pc_note_set(const posting_content_state *state, posting_content_post *post, int64_t now_utc);
void pc_note_use(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void pc_note_held(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void pc_drop_approval(posting_content_state *state, uint32_t slot, uint8_t new_state);
void pc_fill_images(const posting_content_state *state, const posting_content_post *post, posting_content_view *dest);
void pc_fill_place(const posting_content_state *state, const posting_content_pub *pub, posting_content_view *dest);

__attribute__((warn_unused_result)) posting_zone_setting pc_zone_setting(const editorial_rule_zone_set *zone);

__attribute__((warn_unused_result)) uint32_t pc_find_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t pc_find_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t pc_alloc_post(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision);
__attribute__((warn_unused_result)) uint32_t pc_alloc_pub(posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);

#endif
