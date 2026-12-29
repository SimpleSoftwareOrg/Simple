#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_KIT_H

#include "systems/posting/shared/posting_content/posting_content.h"

__attribute__((warn_unused_result)) calendar_event_set posting_content_kit_event_fact(const uint8_t event_id[CALENDAR_ID_BYTES], int64_t start_utc);
__attribute__((warn_unused_result)) bool posting_content_kit_misses_event(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_kit_hash(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                  uint8_t out_hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) editorial_approve_wanted posting_content_kit_approve_wanted(const posting_content_state *state,
                                                                                                const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_kit_event(posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                                                                   int64_t start_utc);
__attribute__((warn_unused_result)) bool posting_content_kit_rule(posting_content_state *state, uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_kit_post(posting_content_state *state, const editorial_post_drafted *fact, const char *text);
__attribute__((warn_unused_result)) bool posting_content_kit_approve(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_content_kit_sent_here(posting_content_state *state);
__attribute__((warn_unused_result)) bool posting_content_kit_approve_held(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
