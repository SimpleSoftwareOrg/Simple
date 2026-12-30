#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_DRAFTING_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_DRAFTING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_route/posting_route.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    DRAFTING_TICK_BATCH_MAX = 16,
    DRAFTING_CHECK_BATCH_MAX = 4,
    DRAFTING_ACTION_BATCH_MAX = 64
};

typedef struct drafting_outlook {
    const drafting_state *state;
    const posting_content_state *content;
    const drafting_route *route;
    const drafting_channel *channel;
    const posting_route_form *form;
    const posting_zone_setting *zone;
    const editorial_channel_desc *desc;
    int64_t now_utc;
    uint16_t window_days;
    uint8_t reserved[6];
} drafting_outlook;

typedef struct drafting_ahead {
    uint32_t fresh;
    uint32_t anew;
} drafting_ahead;

typedef struct drafting_scratch {
    drafting_event merged;
    editorial_draft_wanted draft;
    drafting_event_order order[DRAFTING_EVENTS_CAP];
    draft_form_room room;
    draft_form_draft made;
} drafting_scratch;

_Static_assert(sizeof(drafting_scratch) == 36848, "drafting_scratch is 36,848 bytes");

extern const ev_module drafting_module;

__attribute__((warn_unused_result)) bool drafting_fold(drafting_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) drafting_ahead drafting_look_ahead(const drafting_outlook *look);
__attribute__((warn_unused_result)) bool drafting_is_behind(const drafting_state *state, const posting_content_state *content,
                                                            const uint8_t post_id[EDITORIAL_ID_BYTES]);
void drafting_put_undrafted(posting_view_buf *buf, const drafting_state *state,
                            const posting_content_state *content,
                            const uint8_t event_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t drafting_count_soon(const drafting_state *state, const posting_content_state *content, int64_t now_utc);

#endif
