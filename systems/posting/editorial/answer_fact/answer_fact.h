#ifndef SYSTEMS_POSTING_EDITORIAL_ANSWER_FACT_ANSWER_FACT_H
#define SYSTEMS_POSTING_EDITORIAL_ANSWER_FACT_ANSWER_FACT_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

typedef struct answer_fact_spec {
    const uint8_t *post_id;
    const uint8_t *event_id;
    int64_t period_from_utc;
    int64_t period_to_utc;
    uint32_t revision;
    uint16_t count;
    uint16_t refused_count;
    uint8_t outcome;
    uint8_t audit_outcome;
    uint8_t reason;
    uint8_t has_blob;
    const char *tail;
    uint16_t tail_bytes;
    uint8_t reserved[2];
} answer_fact_spec;

typedef struct answer_fact_call {
    const call_request *call;
    uint8_t action;
    uint8_t reserved[7];
} answer_fact_call;

typedef struct answer_fact_counts {
    uint16_t approved;
    uint16_t refused;
    uint16_t tail_used;
    uint8_t first_reason;
    uint8_t reserved;
} answer_fact_counts;

__attribute__((warn_unused_result)) answer_fact_spec answer_fact_period(int64_t from_utc, int64_t to_utc, const answer_fact_counts *counts, const char *tail);
__attribute__((warn_unused_result)) answer_fact_spec answer_fact_desk(const uint8_t *post_id, const posting_desk_json_result *found);
__attribute__((warn_unused_result)) editorial_posting_answered answer_fact_answered(const answer_fact_call *asked, const answer_fact_spec *spec);
__attribute__((warn_unused_result)) editorial_posting_audited answer_fact_audited(const answer_fact_call *asked, const answer_fact_spec *spec);
void answer_fact_take_words(answer_fact_spec *spec, const posting_view_buf *words);

#endif
