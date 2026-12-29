#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PLANS_POSTING_PLANS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PLANS_POSTING_PLANS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { POSTING_PLANS_CAP = 2048, POSTING_PLANS_ROW_BYTES = 64, POSTING_PLANS_MARK_BYTES = 3 };

typedef enum posting_plans_state {
    POSTING_PLANS_NONE = 0,
    POSTING_PLANS_PLANNED = 1,
    POSTING_PLANS_LOST = 2,
    POSTING_PLANS_ONLINE = 3
} posting_plans_state;

typedef struct posting_plan {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    int64_t start_utc;
    int64_t approved_start_utc;
    uint8_t channel;
    uint8_t state;
    uint8_t written_from[POSTING_PLANS_MARK_BYTES];
    uint8_t online_from[POSTING_PLANS_MARK_BYTES];
} posting_plan;

typedef struct posting_plans {
    posting_plan rows[POSTING_PLANS_CAP];
    uint32_t count;
    uint32_t refused;
} posting_plans;

_Static_assert(sizeof(posting_plan) == POSTING_PLANS_ROW_BYTES, "a plan is 64 bytes");
_Static_assert(sizeof(posting_plans) == POSTING_PLANS_CAP * POSTING_PLANS_ROW_BYTES + 8, "the plans have no hidden bytes");

void posting_plans_drafted(posting_plans *plans, const editorial_post_drafted *event);
void posting_plans_scheduled(posting_plans *plans, const editorial_post_scheduled *event);
void posting_plans_went_out(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES],
                            const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_is_live(posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_gone(posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_plans_note_online(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_plans_note_sent(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t sent_from[POSTING_PLANS_MARK_BYTES]);
__attribute__((warn_unused_result)) bool posting_plans_online_from(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                   const uint8_t source_hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_plans_online_known(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_plans_ended(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_lose(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_lost(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_out(const posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_plan *posting_plans_of(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
