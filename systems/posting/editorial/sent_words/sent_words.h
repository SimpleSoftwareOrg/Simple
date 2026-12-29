#ifndef SYSTEMS_POSTING_EDITORIAL_SENT_WORDS_SENT_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_SENT_WORDS_SENT_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct sent_words_event {
    core_str_t title;
    posting_when_moment sent;
    posting_when_moment now;
    uint8_t is_renamed;
    uint8_t reserved[7];
} sent_words_event;

void sent_words_read(const posting_content_state *content, const uint8_t pub_id[EDITORIAL_ID_BYTES], sent_words_event *dest);
__attribute__((warn_unused_result)) bool sent_words_is_known(const sent_words_event *event);
__attribute__((warn_unused_result)) bool sent_words_differ(const sent_words_event *event);
void sent_words_put_event(posting_view_buf *buf, const sent_words_event *event, const char *lead);
void sent_words_put_old(posting_view_buf *buf, const sent_words_event *event);

#endif
