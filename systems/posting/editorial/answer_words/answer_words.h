#ifndef SYSTEMS_POSTING_EDITORIAL_ANSWER_WORDS_ANSWER_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_ANSWER_WORDS_ANSWER_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct answer_words_item {
    posting_lines_moved moved;
    const uint8_t *post_id;
    const char *field;
    core_str_t quote;
    uint32_t count;
    uint8_t least;
    uint8_t reason;
    uint8_t is_moved;
    uint8_t reserved;
    int32_t shown_day;
    uint32_t most;
    uint8_t padding[4];
} answer_words_item;

typedef struct answer_words_refusal {
    core_str_t text;
    uint32_t match_offset;
    uint32_t match_len;
    uint8_t reason;
    uint8_t mismatch;
    uint8_t reserved[6];
} answer_words_refusal;

__attribute__((warn_unused_result)) size_t answer_words_quote(const answer_words_refusal *refusal, char *out, size_t out_cap);
void answer_words_put_quoted(posting_view_buf *buf, uint8_t reason, core_str_t quote);
void answer_words_text_refusal(posting_view_buf *buf, const answer_words_refusal *refusal);

void answer_words_put_item(char dst[EDITORIAL_POSTING_TAIL_MAX], uint16_t *tail_used, const answer_words_item *item);
typedef struct answer_words_choice {
    uint32_t places;
    uint8_t is_moved;
    uint8_t is_new_day;
    uint8_t reserved[2];
} answer_words_choice;

__attribute__((warn_unused_result)) uint32_t answer_words_approved(ev_bytes tail, uint8_t *post_ids);
void answer_words_period_head(posting_view_buf *buf, const editorial_posting_answered *answer);
void answer_words_period_line(posting_view_buf *buf, const unsigned char *line, size_t len);
void answer_words_reason(posting_view_buf *buf, uint8_t reason);
void answer_words_too_long(posting_view_buf *buf, uint32_t count, uint32_t most);
void answer_words_desk(posting_view_buf *buf, uint32_t count, core_str_t field);
void answer_words_changed_text(posting_view_buf *buf, const editorial_posting_answered *answer, ev_bytes tail);
enum {
    ANSWER_WORDS_APPROVE_NOT_ASKED = 0,
    ANSWER_WORDS_APPROVE_TAKES = 1,
    ANSWER_WORDS_APPROVE_REFUSES = 2,
    ANSWER_WORDS_APPROVE_BEING_SENT = 3
};

void answer_words_edited(posting_view_buf *buf, const editorial_posting_answered *answer, ev_bytes tail,
                         uint8_t approve_verdict);
void answer_words_scheduled(posting_view_buf *buf, const editorial_posting_answered *answer);
void answer_words_cleared(posting_view_buf *buf, const editorial_posting_answered *answer);
void answer_words_decided(posting_view_buf *buf, const editorial_posting_answered *answer);

void answer_words_images(posting_view_buf *buf, const char *names, uint8_t image_count);
void answer_words_cuts(posting_view_buf *buf, uint16_t mask);
void answer_words_text(posting_view_buf *buf, core_str_t text, uint32_t text_len);
void answer_words_no_draft(posting_view_buf *buf, uint8_t channel, const char lang[EDITORIAL_LANG_BYTES],
                           draft_form_status status);
void answer_words_kept(posting_view_buf *buf);
void answer_words_cause(posting_view_buf *buf, uint8_t stale_reason);
void answer_words_facts(posting_view_buf *buf, uint8_t changed, bool is_first);
void answer_words_choose(posting_view_buf *buf, const answer_words_choice *choice);
void answer_words_new_time(posting_view_buf *buf, core_str_t text, size_t keep_free);
void answer_words_new_text(posting_view_buf *buf, core_str_t text, size_t keep_free);
void answer_words_no_new_text(posting_view_buf *buf, draft_form_status status);
void answer_words_drafts_soon(posting_view_buf *buf, uint32_t count);
void answer_words_drafts_later(posting_view_buf *buf, uint32_t count);

#endif
