#include <string.h>

#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"

static bool switch_source_pub_belongs(const posting_content_pub *pub, uint8_t channel) {
    if (pub->used == 0u || pub->channel != channel || pub->mode != POSTING_BOOK_MODE_API || pub->is_closed != 0u) return false;
    return pub->is_handed == 0u;
}

static bool switch_source_is_under_way(const posting_content_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_IN_FLIGHT || pub->state == POSTING_BOOK_PUB_UNKNOWN) return true;
    if (pub->is_call_out != 0u || pub->is_lost != 0u) return true;
    if (pub->deletion == POSTING_BOOK_DELETION_RUNS) return true;
    return pub->change == POSTING_BOOK_CHANGE_CALL_OUT;
}

static bool switch_source_pub_send_state(const posting_content_pub *pub) {
    if (pub->is_final != 0u) return false;
    if (switch_source_is_under_way(pub)) return true;
    return pub->state == POSTING_BOOK_PUB_DUE;
}

static const posting_book_post *switch_source_pub_post(const posting_content_state *content, const posting_content_pub *pub) {
    const uint32_t slot = posting_book_find_post(content->posts, pub->post_id);
    return slot < POSTING_CONTENT_POSTS_CAP ? &content->posts[slot] : NULL;
}

static void switch_source_pub_thing(const switch_source_facts *source, uint32_t slot, uint8_t kind,
                                    switch_source_thing *thing) {
    const posting_content_pub *pub = &source->goes->content->pubs[slot];
    *thing = (switch_source_thing){0};
    thing->source = source;
    thing->post = switch_source_pub_post(source->goes->content, pub);
    thing->post_id = pub->post_id;
    thing->pub_id = pub->pub_id;
    thing->due_utc = kind == SWITCH_LIST_NEW_POST ? pub->due_utc : 0;
    thing->order = pub->order;
    thing->revision = pub->revision;
    thing->kind = kind;
    if (switch_source_is_under_way(pub)) thing->is_under_way = 1u;
}

static bool switch_source_pub_kind(const switch_source_facts *source, const posting_content_pub *pub,
                                   const posting_book_post *post, uint8_t *kind) {
    if (pub->deletion == POSTING_BOOK_DELETION_RUNS) {
        *kind = SWITCH_LIST_DELETION;
        return true;
    }
    if (!switch_source_pub_send_state(pub)) return false;
    *kind = pub->due_utc == 0 ? SWITCH_LIST_NEW_TEXT : SWITCH_LIST_NEW_POST;
    if (switch_source_is_under_way(pub) || *kind != SWITCH_LIST_NEW_POST || post == NULL) return true;
    return !switch_source_event_begun(source->goes->content, post, source->goes->held.now_utc);
}

bool switch_source_pub_row(const switch_source_facts *source, uint32_t slot, switch_list_item *out) {
    const posting_content_pub *pub = &source->goes->content->pubs[slot];
    const posting_book_post *post;
    switch_source_thing thing;
    uint8_t kind;
    if (!switch_source_pub_belongs(pub, source->channel)) return false;
    post = switch_source_pub_post(source->goes->content, pub);
    if (!switch_source_pub_kind(source, pub, post, &kind)) return false;
    if (kind != SWITCH_LIST_DELETION && !switch_source_is_under_way(pub) &&
        (post == NULL || post->revision != pub->revision)) return false;
    switch_source_pub_thing(source, slot, kind, &thing);
    return switch_source_thing_finish(&thing, out);
}
