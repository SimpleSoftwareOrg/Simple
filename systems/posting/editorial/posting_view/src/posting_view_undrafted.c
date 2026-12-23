#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

void posting_view_append_undrafted(posting_view_buf *buf, const posting_view_facts *facts,
                                   const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const drafting_event *event = drafting_event_find(facts->drafting, event_id);
    draft_form_status status = DRAFT_FORM_READY;
    if (event == NULL) return;
    for (uint32_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &facts->drafting->routes[index];
        if (undrafted_status(facts, event, route, &status)) answer_words_no_draft(buf, route->channel, route->lang, status);
    }
}

uint32_t posting_view_drafts_soon(const posting_view_ctx *ctx) {
    const drafting_outlook look = {.state = ctx->facts.drafting, .content = ctx->facts.content,
                                   .now_utc = posting_view_utc(ctx->now_us)};
    drafting_ahead ahead = drafting_look_ahead(&look);
    return ahead.fresh + ahead.anew;
}
