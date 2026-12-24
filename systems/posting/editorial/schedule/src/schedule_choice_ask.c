#include <string.h>

#include "systems/posting/editorial/schedule/schedule_choice.h"

bool schedule_choice_is_open(const schedule_state *schedule, const posts_entry *entry, int64_t due_utc) {
    schedule_req request = {.actor = POSTS_ACTOR_PERSON};
    schedule_result result;
    memcpy(request.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    request.fact.due_utc = due_utc;
    request.fact.revision = entry->revision;
    request.fact.channel = entry->channel;
    return schedule_request(schedule, &request, &result);
}

bool schedule_choice_may_plan(const posts_state *posts, const posts_entry *entry, int64_t due_utc, editorial_rejected *rejected) {
    posts_schedule_req req = {.actor = POSTS_ACTOR_PERSON};
    editorial_post_scheduled fact;
    memcpy(req.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    req.fact.due_utc = due_utc;
    req.fact.revision = entry->revision;
    req.fact.channel = entry->channel;
    return posts_schedule(posts, &req, &fact, rejected);
}

uint8_t schedule_choice_closed_way(const schedule_entry *plan) {
    return plan != NULL && plan->fired != 0 ? POSTING_WHEN_CLOSED_SENT : POSTING_WHEN_CLOSED_UNKNOWN;
}

bool schedule_choice_is_closed(const schedule_state *schedule, const posts_entry *entry, int64_t due_utc, uint8_t form) {
    if (schedule_choice_is_open(schedule, entry, due_utc)) return false;
    return form != POSTING_WHEN_FORM_UTC ||
           schedule_choice_closed_way(schedule_find(schedule, entry->post_id)) == POSTING_WHEN_CLOSED_SENT;
}
