#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static void offer_action_again(ev_out *out, const pub_follow_action *action) {
    editorial_pub_follow_op operation;
    unsigned char *tail;
    memset(&operation, 0, sizeof operation);
    memcpy(operation.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.post_id, action->post_id, EDITORIAL_ID_BYTES);
    operation.revision = action->revision;
    operation.operation = action->operation == CHANNELS_OP_EDIT ? EDITORIAL_FOLLOW_OP_EDIT : EDITORIAL_FOLLOW_OP_DELETE;
    operation.channel = action->channel;
    operation.remote_id_bytes = action->remote_id_bytes;
    tail = pub_follow_emit_pub_follow_op(out, &operation, action->remote_id_bytes);
    if (tail == NULL) return;
    if (action->remote_id_bytes > 0) memcpy(tail, action->remote_id, action->remote_id_bytes);
    ev_commit(out);
}

static void fill_alert(const ev_view *view, const pub_follow_action *action, editorial_pub_follow_alert *alert) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts == NULL ? NULL : posts_find(posts, action->post_id);
    *alert = (editorial_pub_follow_alert){.revision = action->revision, .channel = action->channel, .reason = EDITORIAL_FOLLOW_ALERT_PLACE_MOVED};
    if (action->operation == CHANNELS_OP_EDIT) alert->reason = EDITORIAL_FOLLOW_ALERT_CHANGED;
    memcpy(alert->pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert->post_id, action->post_id, EDITORIAL_ID_BYTES);
    if (post != NULL) memcpy(alert->event_id, post->event_id, EDITORIAL_ID_BYTES);
}

static void give_up_the_change(ev_out *out, const pub_follow_action *action) {
    static const char words[] = "this channel has another destination since then";
    editorial_pub_failed_report report = {.error_bytes = sizeof words - 1u, .channel = action->channel,
                                          .outcome = CHANNELS_RESULT_CONTENT_REFUSED, .actor = EDITORIAL_PUB_ACTOR_SYSTEM,
                                          .sender = EDITORIAL_PUB_ACTOR_SYSTEM};
    unsigned char *tail;
    memcpy(report.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    tail = pub_follow_emit_pub_failed_report(out, &report, sizeof words - 1u);
    if (tail == NULL) return;
    memcpy(tail, words, sizeof words - 1u);
    ev_commit(out);
}

static void leave_to_a_person(const ev_view *view, ev_out *out, const pub_follow_action *action) {
    editorial_pub_follow_alert alert;
    fill_alert(view, action, &alert);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

static bool place_holds(const ev_view *view, const pub_follow_action *action) {
    const publications_record *record = publications_by_id(pub_follow_read_publications(view), action->old_pub_id);
    return sent_place_holds(&(sent_place_source){.content = pub_follow_read_content(view)}, record);
}

void pub_follow_offer_again(const ev_view *view, uint8_t channel, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    uint32_t count = pub_follow_count(follow);
    uint32_t offered = 0;
    bool has_given_up = false;
    for (uint32_t index = 0; index < count && offered < PUB_FOLLOW_OFFERS_MAX; index++) {
        const pub_follow_action *action = &follow->actions[index];
        if (action->channel != channel || action->status != PUB_FOLLOW_STATUS_PENDING) continue;
        offered++;
        if (place_holds(view, action)) {
            offer_action_again(out, action);
            continue;
        }
        leave_to_a_person(view, out, action);
        if (action->operation != CHANNELS_OP_EDIT || has_given_up) continue;
        give_up_the_change(out, action);
        has_given_up = true;
    }
}
