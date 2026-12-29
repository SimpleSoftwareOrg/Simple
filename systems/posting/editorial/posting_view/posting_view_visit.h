#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_VISIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_VISIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view.h"

typedef void (*posting_view_waiting_fn)(const posting_page_wait_source *source, const void *user);
typedef void (*posting_view_show_fn)(const posting_page_show_source *source, const void *user);
typedef bool (*posting_view_skip_fn)(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]);

enum {
    POSTING_VIEW_LIST_WAITING = 0,
    POSTING_VIEW_LIST_PLANNED = 1,
    POSTING_VIEW_LIST_NOT_SENT = 2
};

typedef struct posting_view_waiting_ask {
    const uint8_t *after;
    posting_view_waiting_fn visit;
    const void *user;
    posting_view_skip_fn skip_post;
    const void *skip_ctx;
    uint32_t rows;
    uint8_t list;
    uint8_t with_left;
    uint8_t reserved[2];
} posting_view_waiting_ask;

typedef struct posting_view_show_ask {
    const uint8_t *post_id;
    posting_view_show_fn visit;
    const void *user;
} posting_view_show_ask;

void posting_view_note_waiting(const posting_view_facts *facts);
void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch,
                                const posting_view_waiting_ask *ask);
__attribute__((warn_unused_result)) bool posting_view_visit_show(const posting_view_facts *facts, void *room, const posting_view_show_ask *ask);
__attribute__((warn_unused_result)) bool posting_view_count_waiting(const posting_view_facts *facts, posting_view_scratch *scratch,
                                                                    const posting_sheets_viewer *viewer, uint32_t *count);

#endif
