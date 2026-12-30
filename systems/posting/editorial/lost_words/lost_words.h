#ifndef SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/held_words/held_words.h"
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

typedef enum lost_words_quiet_kind {
    LOST_WORDS_QUIET_NONE = 0,
    LOST_WORDS_QUIET_EDIT,
    LOST_WORDS_QUIET_APPROVE,
    LOST_WORDS_QUIET_SCHEDULE,
    LOST_WORDS_QUIET_WRITE_AGAIN,
    LOST_WORDS_QUIET_REPLACE,
    LOST_WORDS_QUIET_SETTLE,
    LOST_WORDS_QUIET_ONLINE_EDIT,
    LOST_WORDS_QUIET_ONLINE_APPROVE,
    LOST_WORDS_QUIET_ONLINE_SCHEDULE,
    LOST_WORDS_QUIET_ONLINE_WRITE_AGAIN,
    LOST_WORDS_QUIET_ONLINE_REPLACE,
    LOST_WORDS_QUIET_ONLINE_REPLACE_DRAFT,
    LOST_WORDS_QUIET_TOO_LONG_STALE,
    LOST_WORDS_QUIET_TOO_LONG_APPROVED,
    LOST_WORDS_QUIET_PLAN_WITHDRAW,
    LOST_WORDS_QUIET_HELD_NO_CHANGE,
    LOST_WORDS_QUIET_HELD_NO_WAY,
    LOST_WORDS_QUIET_HELD_BY_A_PERSON,
    LOST_WORDS_QUIET_HELD_HIDDEN,
    LOST_WORDS_QUIET_HELD_SEND_REFUSED,
    LOST_WORDS_QUIET_HELD_FREE,
    LOST_WORDS_QUIET_HELD_STALE_PUBLIC,
    LOST_WORDS_QUIET_HELD_OLDER_PACK,
    LOST_WORDS_QUIET_COUNT
} lost_words_quiet_kind;

typedef struct lost_words_step {
    const char *action;
    const char *todo;
    const uint8_t *pub_id;
    const char *typed;
    uint16_t typed_len;
    uint8_t names_a_day;
    uint8_t sends;
    uint8_t quiet_kind;
    uint8_t reserved[3];
} lost_words_step;

__attribute__((warn_unused_result)) lost_words_step lost_words_with_number(lost_words_step step, core_str_t number);
__attribute__((warn_unused_result)) core_str_t lost_words_number(const lost_words_step *step);
void lost_words_why(posting_view_buf *buf, const lost_words_plan *plan);
__attribute__((warn_unused_result)) bool lost_words_rule_why(posting_view_buf *buf, const lost_words_rule *rule);
void lost_words_rule_write_why(posting_view_buf *buf, const lost_words_rule *rule);
__attribute__((warn_unused_result)) bool lost_words_rule_parts(posting_view_buf *buf, const lost_words_rule *rule);
__attribute__((warn_unused_result)) uint8_t lost_words_rule_sends(const lost_words_rule *rule);
__attribute__((warn_unused_result)) bool lost_words_rule_todo_of(const lost_words_rule *rule, const char **out_todo);
__attribute__((warn_unused_result)) lost_words_step lost_words_settle(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                    uint8_t post_state);
void lost_words_put_action(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) lost_words_step lost_words_quiet_text(bool all_quiet, lost_words_step step);
__attribute__((warn_unused_result)) lost_words_step lost_words_held_step(held_words_row row, held_words_step held, uint8_t names_a_day);
__attribute__((warn_unused_result)) lost_words_step lost_words_quiet_short(bool all_quiet, lost_words_step step, uint8_t state);
__attribute__((warn_unused_result)) lost_words_step lost_words_quiet_plan(bool all_quiet, lost_words_step step);

#endif
