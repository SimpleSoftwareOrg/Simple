#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_APPROVAL_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_APPROVAL_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    APPROVAL_WORDS_NOT_HELD = 14,
    APPROVAL_WORDS_MAX = 640
};

typedef struct approval_words_case {
    const char *lead;
    const posting_content_state *content;
    const posting_content_approval *found;
    uint8_t why;
    uint8_t composed;
    uint8_t reserved[6];
} approval_words_case;

typedef struct approval_words_post {
    const posting_content_state *content;
    const uint8_t *post_id;
    const uint8_t *event_id;
    int64_t event_start_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t reason;
    uint8_t for_send;
} approval_words_post;

uint8_t approval_words_check(const approval_words_post *post, const uint8_t asked[EDITORIAL_HASH_BYTES],
                             posting_content_approval *found);
bool approval_words_may_plan(const approval_words_post *post, posting_content_approval *found);
bool approval_words_refuse(posting_view_buf *buf, const approval_words_post *post, const char *lead,
                           posting_content_approval *found);
bool approval_words_event_hidden(const approval_words_post *post);
int64_t approval_words_start(const approval_words_post *post);
void approval_words_show(posting_view_buf *buf, const approval_words_post *post);
void approval_words_moved_button(posting_view_buf *buf, const posting_content_state *content,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES]);

uint8_t approval_words_send_why(const posting_content_approval *found);
uint8_t approval_words_why(const posting_content_approval *found, uint8_t state);
void approval_words_put_why(posting_view_buf *buf, const approval_words_case *item);
void approval_words_say(posting_view_buf *buf, const approval_words_case *item);
void approval_words_button(posting_view_buf *buf, const posting_content_button *button);
void approval_words_addresses(posting_view_buf *buf, const posting_content_approval *found);

#endif
