#ifndef SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_TESTS_SWITCH_SOURCE_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_TESTS_SWITCH_SOURCE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/switch_list/switch_list.h"

__attribute__((warn_unused_result)) posting_content_state *switch_source_kit_state(void);
void switch_source_kit_clear(void);
void switch_source_kit_channel(uint8_t channel, uint8_t mode, uint16_t flags);
void switch_source_kit_place(uint8_t channel, const char *value);
void switch_source_kit_account(uint8_t channel, uint8_t account);
void switch_source_kit_route_place(uint8_t channel, const char *value);
void switch_source_kit_pub_sent(posting_content_pub *pub);
void switch_source_kit_enable(uint8_t channel, uint8_t enabled);
void switch_source_kit_limits(uint8_t channel, uint32_t text_max, uint32_t caption_max);
void switch_source_kit_forbid(const char *word);
void switch_source_kit_key_missing(void);
void switch_source_kit_key_there(void);
void switch_source_kit_off(uint8_t channel, bool is_on);
void switch_source_kit_pause(uint8_t channel, int64_t now_utc, uint32_t seconds);
void switch_source_kit_stop(uint8_t channel, int64_t now_utc);
void switch_source_kit_quiet_day(int32_t local_day, uint64_t order);
__attribute__((warn_unused_result)) posting_content_post *switch_source_kit_post(uint8_t mark, uint8_t channel);
__attribute__((warn_unused_result)) posting_content_pub *switch_source_kit_pub(uint8_t mark, const posting_content_post *post);
__attribute__((warn_unused_result)) bool switch_source_kit_approve(posting_book_post *post, uint8_t form);
void switch_source_kit_id(uint8_t out[POSTING_BOOK_ID_BYTES], uint8_t mark);
__attribute__((warn_unused_result)) goes_out_facts switch_source_kit_goes(int64_t now_utc);
__attribute__((warn_unused_result)) bool switch_source_kit_call(uint8_t channel, int64_t now_utc, uint32_t place, switch_list_item *out);

#endif
