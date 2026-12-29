#ifndef SYSTEMS_POSTING_EDITORIAL_NAMED_NIGHTS_NAMED_NIGHTS_H
#define SYSTEMS_POSTING_EDITORIAL_NAMED_NIGHTS_NAMED_NIGHTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/week_watch/week_watch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct named_nights {
    editorial_post_names_set fact;
    uint8_t is_given;
    uint8_t is_new;
    uint8_t reserved[6];
} named_nights;

typedef struct named_nights_ask {
    const posting_content_state *content;
    const week_watch_state *week;
    const uint8_t *post_id;
    const uint8_t *event_id;
    int64_t now_utc;
    int64_t start_utc;
} named_nights_ask;

__attribute__((warn_unused_result)) bool named_nights_read(const json_value_t *events, named_nights *given);
__attribute__((warn_unused_result)) const char *named_nights_form(void);
__attribute__((warn_unused_result)) bool named_nights_unread(posting_view_buf *words, const json_value_t *events, bool is_inline, named_nights *given);
__attribute__((warn_unused_result)) bool named_nights_refused(posting_view_buf *words, const named_nights_ask *ask, named_nights *given);
__attribute__((warn_unused_result)) named_nights_ask named_nights_ask_of(const posting_content_state *content, const week_watch_state *week,
                                                                         const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) bool named_nights_put_days(posting_view_buf *words, const named_nights_ask *ask, const named_nights *given,
                                                               core_str_t text);

#endif
