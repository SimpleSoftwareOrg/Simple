#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

posting_when_place posting_ask_place_of(const posting_ask_facts *facts, const posts_entry *entry) {
    return (posting_when_place){.title = drafting_event_title(facts->drafting, entry->event_id),
                                .channel_name = drafting_channel_name(facts->drafting, entry->channel),
                                .channel = entry->channel,
                                .mode = schedule_channel_mode(facts->schedule, entry->channel),
                                .goes_nowhere = posting_content_goes_nowhere(facts->content, entry->post_id) ? 1u : 0u};
}

bool posting_ask_pictures_missing(const posting_ask_facts *facts, const posts_entry *entry, uint8_t *out_least) {
    posting_content_channel channel;
    if (!posting_content_channel_of(facts->content, entry->channel, &channel) || channel.has_desc == 0) {
        return false;
    }
    *out_least = channel.desc.image_min;
    return entry->image_count < channel.desc.image_min;
}

void posting_ask_refuse_pictures(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    posting_when_place place;
    uint8_t least = 0u;
    if (entry == NULL || !posting_ask_pictures_missing(&run->facts, entry, &least)) {
        return;
    }
    place = posting_ask_place_of(&run->facts, entry);
    need_words_refuse_pictures(&words, &(need_words_post){.state = entry->state, .pictures = entry->image_count, .pictures_least = least,
                               .no_event = posting_lines_event(run->facts.content, entry->event_id) == NULL ? 1u : 0u}, &place);
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_TOO_FEW_PICTURES, &words);
}
