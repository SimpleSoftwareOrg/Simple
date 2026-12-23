#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static bool was_answered_to_us(const publications_book *book, const publications_record *record) {
    const core_str_t number = publications_remote_id(book, record);
    const uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (other->is_number_answered == 0 || other->channel != record->channel) continue;
        if (memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (message_number_same(publications_remote_id(book, other), number, true)) return true;
    }
    return false;
}

static bool is_still_ours(const ev_view *view, const publications_record *record) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    if (pub_follow_mark_for(follow, record->pub_id, record->channel) != NULL) return false;
    if (pub_follow_number_is_typed(pub_follow_read_publications(view), record)) return false;
    if (!was_answered_to_us(pub_follow_read_publications(view), record)) return false;
    return sent_place_holds(&(sent_place_source){.content = pub_follow_read_content(view)}, record);
}

void pub_follow_on_gone(const ev_view *view, const ev_head *head, const channels_gone *event, ev_out *out) {
    const publications_record *record;
    editorial_pub_follow_closed closed;
    (void)head;
    if (event->absent_count < CHANNELS_GONE_CERTAIN_CHECKS) return;
    record = publications_by_id(pub_follow_read_publications(view), event->pub_id);
    if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE || record->channel != event->channel) return;
    if (!is_still_ours(view, record)) return;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
    closed.channel = record->channel;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
    (void)pub_follow_emit_pub_follow_closed(out, &closed);
}
