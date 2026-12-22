#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static const char *undrafted_reason(draft_form_status status) {
    if (status == DRAFT_FORM_NO_TIME) return "the venue's time zone is not set";
    if (status == DRAFT_FORM_TOO_LONG) return "its name and date do not fit the text limit";
    return "its form cannot be used";
}

static bool undrafted_status(const posting_view_facts *facts, const drafting_event *event, const drafting_route *route,
                             draft_form_status *status) {
    draft_form_aim aim = {.content = facts->content, .channel = route->channel, .lang = {route->lang[0], route->lang[1]}};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!drafting_route_matches(facts->drafting, route, event)) return false;
    if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) return false;
    if (drafting_post_find(facts->drafting, post_id) != NULL) return false;
    *status = drafting_build(event, aim, NULL, NULL);
    return *status != DRAFT_FORM_READY;
}

static void append_undrafted_row(posting_view_buf *buf, const drafting_route *route, draft_form_status status) {
    size_t mark = buf->used;
    if (buf->overflow) return;
    posting_view_buf_cstr(buf, "ch=");
    posting_view_buf_u64(buf, route->channel);
    posting_view_buf_cstr(buf, " lang=");
    posting_view_buf_plain(buf, route->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_cstr(buf, " post=none, no draft: ");
    posting_view_buf_cstr(buf, undrafted_reason(status));
    posting_view_buf_raw(buf, "\n", 1u);
    if (buf->overflow) buf->used = mark;
}

void posting_view_append_undrafted(posting_view_buf *buf, const posting_view_facts *facts,
                                   const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const drafting_event *event = drafting_event_find(facts->drafting, event_id);
    draft_form_status status = DRAFT_FORM_READY;
    if (event == NULL) return;
    for (uint32_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &facts->drafting->routes[index];
        if (undrafted_status(facts, event, route, &status)) append_undrafted_row(buf, route, status);
    }
}
