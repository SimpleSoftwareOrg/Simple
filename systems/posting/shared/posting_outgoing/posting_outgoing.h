#ifndef SYSTEMS_POSTING_SHARED_POSTING_OUTGOING_POSTING_OUTGOING_H
#define SYSTEMS_POSTING_SHARED_POSTING_OUTGOING_POSTING_OUTGOING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content_desk/posting_content_desk.h"

typedef enum posting_outgoing_field {
    POSTING_OUTGOING_NONE = 0,
    POSTING_OUTGOING_TEXT = 1,
    POSTING_OUTGOING_EVENT_NAME = 2,
    POSTING_OUTGOING_PAGE_ADDRESS = 3,
    POSTING_OUTGOING_SHORT_TEXT = 4,
    POSTING_OUTGOING_LINEUP = 5,
    POSTING_OUTGOING_DRESS_CODE = 6,
    POSTING_OUTGOING_TICKET_NAME = 7,
    POSTING_OUTGOING_TICKET_PRICE = 8,
    POSTING_OUTGOING_FIELDS_END = 9
} posting_outgoing_field;

enum {
    POSTING_OUTGOING_ITEMS = 48,
    POSTING_OUTGOING_QUOTE_MAX = 48,
    POSTING_OUTGOING_WORDS_MAX = 256
};

typedef struct posting_outgoing_post {
    const uint8_t *event_id;
    core_str_t text;
    uint8_t channel;
    char lang[EDITORIAL_LANG_BYTES];
} posting_outgoing_post;

typedef struct posting_outgoing_item {
    core_str_t value;
    uint8_t field;
    uint8_t reserved[7];
} posting_outgoing_item;

typedef struct posting_outgoing_list {
    posting_outgoing_item items[POSTING_OUTGOING_ITEMS];
    posting_content_desk_data plan;
    char slug[POSTING_BUTTON_SLUG_MAX];
    uint32_t count;
    uint8_t has_ticket_price;
    uint8_t reserved[3];
} posting_outgoing_list;

typedef struct posting_outgoing_refusal {
    uint8_t field;
    uint8_t is_price;
    char quoted[POSTING_OUTGOING_QUOTE_MAX + 1];
} posting_outgoing_refusal;

/* The values point into the content, the post's text and the list itself. */
void posting_outgoing_read(const posting_content_state *content, const posting_outgoing_post *post, posting_outgoing_list *list);

/* The words found, cut at a whole character; a line break or other control sign becomes a space. */
void posting_outgoing_quote(posting_outgoing_refusal *refusal, core_str_t found);

/* What is wrong, the words found and where they are changed, without a full stop. 0 for a refusal that names no field. */
size_t posting_outgoing_write(const posting_outgoing_refusal *refusal, char out[POSTING_OUTGOING_WORDS_MAX]);

#endif
