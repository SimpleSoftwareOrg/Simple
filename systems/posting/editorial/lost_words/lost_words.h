#ifndef SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H

#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct lost_words_plan {
    const posting_content_state *content;
    const uint8_t *post_id;
    int64_t approved_start_utc;
    uint8_t stale_reason;
    uint8_t reserved[7];
} lost_words_plan;

typedef struct lost_words_rule {
    const char *text;
    size_t text_len;
    uint32_t match_offset;
    uint32_t match_len;
    uint8_t reason;
    uint8_t in_event_name;
    uint8_t is_online;
    uint8_t all_quiet;
    uint8_t reserved[4];
} lost_words_rule;

typedef struct lost_words_step {
    const char *action;
    const char *todo;
    const uint8_t *pub_id;
    const char *typed;
    uint16_t typed_len;
    uint8_t names_a_day;
    uint8_t sends;
    uint8_t reserved[4];
} lost_words_step;

lost_words_step lost_words_with_number(lost_words_step step, core_str_t number);
core_str_t lost_words_number(const lost_words_step *step);
void lost_words_why(posting_view_buf *buf, const lost_words_plan *plan);
bool lost_words_rule_why(posting_view_buf *buf, const lost_words_rule *rule);
bool lost_words_rule_parts(posting_view_buf *buf, const lost_words_rule *rule);
uint8_t lost_words_rule_sends(const lost_words_rule *rule);
bool lost_words_rule_todo_of(const lost_words_rule *rule, const char **out_todo);
lost_words_step lost_words_settle(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state);
void lost_words_put_action(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
