#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"

static bool switch_source_place_ok(const switch_source_facts *source, uint32_t place) {
    if (source == NULL || source->goes == NULL || source->goes->content == NULL) return false;
    if (source->channel == 0u || source->channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    return place < SWITCH_SOURCE_PLACES;
}

bool switch_source_read(const void *facts, uint32_t place, switch_list_item *out) {
    const switch_source_facts *source = facts;
    if (out == NULL || !switch_source_place_ok(source, place)) return false;
    *out = (switch_list_item){0};
    if (posting_content_by_hand(source->goes->content, source->channel)) return false;
    if (place < POSTING_CONTENT_POSTS_CAP) return switch_source_post_row(source, place, out);
    return switch_source_pub_row(source, place - POSTING_CONTENT_POSTS_CAP, out);
}
