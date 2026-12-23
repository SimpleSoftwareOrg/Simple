#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char DESK_ASK_CHANGED[] = "bad_content: the post changed after the approval";
static const char DESK_ASK_UNKNOWN[] = "bad_content: the post is not known here";

static const char *desk_ask_event_refusal(uint8_t event_why) {
    if (event_why == POSTING_APPROVAL_EVENT_CANCELLED) return "bad_content: the event was cancelled";
    if (event_why == POSTING_APPROVAL_EVENT_MOVED) return "bad_content: the event moved";
    if (event_why == POSTING_APPROVAL_EVENT_OVER) return "bad_content: the event is over";
    if (event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return "bad_content: the event is not public";
    return "bad_content: the event is gone";
}

static bool desk_ask_post_withdrawn(const posting_content_state *content, const uint8_t post_id[ASSIST_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &content->posts[slot];
        if (post->used == 0 || memcmp(post->post_id, post_id, ASSIST_ID_BYTES) != 0) continue;
        return post->state == EDITORIAL_POST_WITHDRAWN_STATE;
    }
    return false;
}

static bool desk_ask_same_approval(const desk_ask_run *run, const desk_job_summary *job) {
    const posting_content_view *content = &run->scratch->content;
    uint8_t check_hash[EDITORIAL_HASH_BYTES];
    if (content->approved == 0 || content->revision != job->revision) return false;
    if (memcmp(content->post_id, job->post_id, ASSIST_ID_BYTES) != 0) return false;
    if (!posting_content_post_hash(run->facts.content, job->post_id, job->revision, check_hash)) return false;
    return memcmp(check_hash, job->approval_hash, ASSIST_HASH_BYTES) == 0;
}

static const char *desk_ask_post_refusal(const desk_ask_run *run, const desk_job_summary *job) {
    posting_content_approval *found = &run->scratch->approval;
    if (!posting_content_approval_of(run->facts.content, job->post_id, found)) return DESK_ASK_UNKNOWN;
    if (found->event_why != POSTING_APPROVAL_OK) return desk_ask_event_refusal(found->event_why);
    if (desk_ask_post_withdrawn(run->facts.content, job->post_id)) return "bad_content: the post was withdrawn";
    if (run->scratch->content.starts_past != 0) return "bad_content: the event has already begun";
    if (found->revision != job->revision) return DESK_ASK_CHANGED;
    if (found->send_why == POSTING_APPROVAL_NOT_APPROVED) return "bad_content: nobody has approved this post";
    if (found->send_why != POSTING_APPROVAL_OK) return DESK_ASK_CHANGED;
    return desk_ask_same_approval(run, job) ? NULL : DESK_ASK_CHANGED;
}

static bool desk_ask_channel_open(const posting_content_state *content, uint8_t channel) {
    posting_content_channel slot;
    if (!posting_content_channel_of(content, channel, &slot)) return false;
    return slot.enabled == 1u && slot.mode == EDITORIAL_MODE_DESK;
}

const char *desk_ask_send_refusal(const desk_ask_run *run, const desk_job_summary *job) {
    posting_content_view *content = &run->scratch->content;
    const char *refusal;
    if (!posting_content_lookup(run->facts.content, job->pub_id, content)) return DESK_ASK_UNKNOWN;
    refusal = desk_ask_post_refusal(run, job);
    if (refusal != NULL) return refusal;
    if (!desk_ask_channel_open(run->facts.content, job->channel)) return "bad_content: the channel is switched off";
    if (content->pub_state == EDITORIAL_PUB_DUE_STATE || content->pub_state == EDITORIAL_PUB_IN_FLIGHT_STATE) return NULL;
    return "bad_content: the post is already closed";
}
