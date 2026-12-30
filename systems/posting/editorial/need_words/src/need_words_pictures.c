#include "systems/posting/editorial/need_words/need_words.h"

bool need_words_pictures_missing(const posting_content_state *content, const posts_entry *entry, uint8_t *out_least) {
    posting_content_channel channel;
    if (!posting_content_channel_of(content, entry->channel, &channel) || channel.has_desc == 0) {
        return false;
    }
    *out_least = channel.desc.image_min;
    return entry->image_count < channel.desc.image_min;
}

bool need_words_refuse_entry(posting_view_buf *buf, const posting_content_state *content,
                             const posts_entry *entry, const posting_when_place *place) {
    uint8_t least = 0u;
    need_words_post post;
    if (entry == NULL || !need_words_pictures_missing(content, entry, &least)) return false;
    post = (need_words_post){.state = entry->state, .pictures = entry->image_count, .pictures_least = least,
                             .no_event = posting_lines_event(content, entry->event_id) == NULL ? 1u : 0u};
    need_words_refuse_pictures(buf, &post, place);
    return true;
}
