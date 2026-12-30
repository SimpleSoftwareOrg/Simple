#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static bool drafting_undrafted_status(const drafting_outlook *look, const drafting_event *event,
                                      draft_form_status *status) {
    draft_form_aim aim = {.content = look->content, .channel = look->route->channel,
                          .lang = {look->route->lang[0], look->route->lang[1]}};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!drafting_route_matches(look->state, look->route, event)) return false;
    if (!drafting_post_id(event->event_id, look->route->channel, look->route->lang, post_id)) return false;
    if (drafting_post_find(look->state, post_id) != NULL) return false;
    *status = drafting_build(event, aim, NULL, NULL);
    return *status != DRAFT_FORM_READY;
}

void drafting_put_undrafted(posting_view_buf *buf, const drafting_state *state,
                            const posting_content_state *content,
                            const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const drafting_event *event = drafting_event_find(state, event_id);
    draft_form_status status = DRAFT_FORM_READY;
    if (buf == NULL || state == NULL || content == NULL || event == NULL) return;
    for (uint32_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_outlook look = {.state = state, .content = content, .route = &state->routes[index]};
        if (drafting_undrafted_status(&look, event, &status)) {
            answer_words_no_draft(buf, look.route->channel, look.route->lang, status);
        }
    }
}

uint32_t drafting_count_soon(const drafting_state *state, const posting_content_state *content, int64_t now_utc) {
    const drafting_outlook look = {.state = state, .content = content, .now_utc = now_utc};
    drafting_ahead ahead = drafting_look_ahead(&look);
    return ahead.fresh + ahead.anew;
}
