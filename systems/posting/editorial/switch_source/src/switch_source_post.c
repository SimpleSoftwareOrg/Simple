#include <string.h>

#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"

static const posting_content_pub *switch_source_own_pub(const posting_content_state *content,
                                                        const posting_book_post *post) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || pub->revision != post->revision || pub->channel != post->channel) continue;
        if (memcmp(pub->post_id, post->post_id, POSTING_BOOK_ID_BYTES) == 0) return pub;
    }
    return NULL;
}

static bool switch_source_post_is_change(const posting_content_state *content, const posting_book_post *post) {
    const posting_content_pub *own = switch_source_own_pub(content, post);
    if (own != NULL) return own->due_utc == 0;
    return post->approval_form == PC_FORM_EDIT;
}

bool switch_source_event_begun(const posting_content_state *content, const posting_book_post *post, int64_t now_utc) {
    const uint32_t slot = posting_event_book_find(content->events, post->event_id);
    int64_t start = post->event_start_utc;
    if (posting_approval_has_no_event(post->event_id)) return false;
    if (slot < POSTING_CONTENT_EVENTS_CAP && content->events[slot].has_core != 0u) start = content->events[slot].start_utc;
    return start > 0 && now_utc >= start;
}

static bool switch_source_pub_matches(const posting_content_pub *pub, const posting_book_post *post) {
    if (pub->used == 0u || pub->revision != post->revision || pub->channel != post->channel) return false;
    return memcmp(pub->post_id, post->post_id, POSTING_BOOK_ID_BYTES) == 0;
}

static bool switch_source_has_pub_row(const switch_source_facts *source, const posting_book_post *post) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &source->goes->content->pubs[slot];
        switch_list_item other;
        if (!switch_source_pub_matches(pub, post)) continue;
        if (switch_source_pub_row(source, slot, &other)) return true;
    }
    return false;
}

static void switch_source_post_thing(const switch_source_facts *source, const posting_book_post *post,
                                     bool is_change, switch_source_thing *thing) {
    *thing = (switch_source_thing){0};
    thing->source = source;
    thing->post = post;
    thing->post_id = post->post_id;
    thing->due_utc = post->due_utc;
    thing->order = post->order;
    thing->revision = post->revision;
    thing->kind = is_change ? SWITCH_LIST_NEW_TEXT : SWITCH_LIST_NEW_POST;
}

static bool switch_source_post_listed(const posting_book_post *post, uint8_t channel) {
    if (post->used == 0u || post->channel != channel) return false;
    if (post->is_kept_back != 0u || post->missed != 0u || post->is_live != 0u) return false;
    return post->state == POSTING_BOOK_POST_APPROVED || post->state == POSTING_BOOK_POST_SCHEDULED;
}

bool switch_source_post_row(const switch_source_facts *source, uint32_t slot, switch_list_item *out) {
    const posting_book_post *post = &source->goes->content->posts[slot];
    switch_source_thing thing;
    bool is_change;
    if (!switch_source_post_listed(post, source->channel)) return false;
    is_change = switch_source_post_is_change(source->goes->content, post);
    if (!is_change && switch_source_event_begun(source->goes->content, post, source->goes->held.now_utc)) return false;
    if (switch_source_has_pub_row(source, post)) return false;
    switch_source_post_thing(source, post, is_change, &thing);
    return switch_source_thing_finish(&thing, out);
}
