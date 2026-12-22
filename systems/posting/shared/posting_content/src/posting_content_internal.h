#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"

static const uint32_t PC_NO_SLOT = 0xFFFFFFFFu;

enum {
    PC_MICROS_PER_SECOND = 1000000,
    PC_OFFSET_LIMIT_S = 64800,
    PC_SECONDS_PER_DAY = 86400,
    PC_SECONDS_PER_HOUR = 3600,
    PC_SECONDS_PER_MINUTE = 60,
    PC_LAST_DAY = 84005,
    PC_FIRST_YEAR = 1970,
    PC_LAST_YEAR = 2199
};

bool pc_all_zero(const void *bytes, size_t count);
bool pc_valid_https_url(const char *url, size_t len, size_t max_len);
bool pc_url_matches_base(const posting_content_state *state, const char *url, size_t url_len);
bool pc_valid_variant(const char *name, size_t len);
bool pc_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
bool pc_content_hash(const posting_content_post *post, uint8_t out[EDITORIAL_HASH_BYTES]);

bool pc_zone_valid(const editorial_rule_zone_set *zone);
int32_t pc_zone_offset_s(const editorial_rule_zone_set *zone, int64_t utc);
bool pc_utc_to_local_date(const editorial_rule_zone_set *zone, int64_t utc, post_local_date *out);

uint32_t pc_find_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
uint32_t pc_find_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]);
uint32_t pc_alloc_post(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
uint32_t pc_alloc_pub(posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint32_t pc_alloc_event(posting_content_state *state, const ev_head *head,
                        const uint8_t event_id[CALENDAR_ID_BYTES], const int64_t *end_utc);

#endif
