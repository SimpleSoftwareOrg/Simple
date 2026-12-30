#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_TEXT_WEEK_TEXT_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_TEXT_WEEK_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"

enum {
    WEEK_TEXT_EVENTS_MAX = POSTING_EVENT_SEATS,
    WEEK_TEXT_LINE_MAX = 300,
    WEEK_TEXT_DAYS = 7,
    WEEK_TEXT_NIGHT_END_HOUR = 6
};

typedef enum week_text_form {
    WEEK_TEXT_FORM_NONE = 0,
    WEEK_TEXT_FORM_FULL = 1,
    WEEK_TEXT_FORM_NO_LINKS = 2,
    WEEK_TEXT_FORM_SHORT = 3
} week_text_form;

typedef enum week_text_outcome {
    WEEK_TEXT_OK = 0,
    WEEK_TEXT_EMPTY = 1,
    WEEK_TEXT_TOO_LONG = 2,
    WEEK_TEXT_DUPLICATE_ID = 3,
    WEEK_TEXT_NO_TITLE = 4,
    WEEK_TEXT_BAD_TEXT = 5,
    WEEK_TEXT_BAD_LANGUAGE = 6,
    WEEK_TEXT_TOO_MANY_EVENTS = 7,
    WEEK_TEXT_NO_SPACE = 8,
    WEEK_TEXT_BAD_DATE = 9,
    WEEK_TEXT_BAD_ARG = 10,
    WEEK_TEXT_LINE_TOO_LONG = 11
} week_text_outcome;

typedef struct week_text_event {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    core_str_t title;
    post_local_date start;
    post_local_date end;
    core_str_t link;
    uint8_t has_end;
    uint8_t is_cancelled;
    uint8_t reserved[6];
} week_text_event;

typedef struct week_text_ask {
    post_local_date first_day;
    core_str_t opening;
    core_str_t closing;
    const week_text_event *events;
    size_t event_count;
    uint32_t text_max_units;
    uint32_t caption_max_units;
    uint8_t language;
    uint8_t service;
    uint8_t with_picture;
    uint8_t with_links;
    uint8_t reserved[4];
} week_text_ask;

typedef struct week_text_out {
    char *text;
    size_t cap;
    size_t used;
    uint64_t units;
    uint64_t over_by;
    uint32_t limit;
    uint32_t event_count;
    uint32_t cancelled;
    uint8_t form;
    uint8_t outcome;
    uint8_t links_open;
    uint8_t has_opening;
    uint8_t has_closing;
    uint8_t picture_open;
    uint8_t reserved[2];
} week_text_out;

void week_text_make(const week_text_ask *ask, week_text_out *out);
__attribute__((warn_unused_result)) week_text_outcome week_text_build(const week_text_ask *ask, week_text_out *out);
void week_text_say_refusal(posting_view_buf *buf, const week_text_out *out);

#endif
