#include "systems/posting/editorial/need_words/need_words.h"

bool need_words_pictures_missing(const posting_content_state *content, const posts_entry *entry, uint8_t *out_least) {
    posting_content_channel channel;
    if (!posting_content_channel_of(content, entry->channel, &channel) || channel.has_desc == 0) {
        return false;
    }
    *out_least = channel.desc.image_min;
    return entry->image_count < channel.desc.image_min;
}
