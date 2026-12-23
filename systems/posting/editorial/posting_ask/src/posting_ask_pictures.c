#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static core_str_t channel_name_of(const drafting_state *drafting, uint8_t channel) {
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &drafting->channels[slot];
        if (found->used != 0 && found->channel == channel && found->name_bytes <= EDITORIAL_CHANNEL_NAME_MAX) {
            return (core_str_t){found->name, found->name_bytes};
        }
    }
    return (core_str_t){NULL, 0};
}

static core_str_t event_title_of(const drafting_state *drafting, const posts_entry *entry) {
    const drafting_event *event = drafting_event_find(drafting, entry->event_id);
    if (event == NULL || event->name_len > CALENDAR_TEXT_MAX) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){event->name, event->name_len};
}

posting_when_place posting_ask_place_of(const posting_ask_facts *facts, const posts_entry *entry) {
    return (posting_when_place){.title = event_title_of(facts->drafting, entry),
                                .channel_name = channel_name_of(facts->drafting, entry->channel),
                                .channel = entry->channel,
                                .mode = schedule_channel_mode(facts->schedule, entry->channel)};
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
    posting_view_buf_cstr(&words, "Refused: this post has ");
    posting_view_buf_u64(&words, entry->image_count);
    posting_view_buf_cstr(&words, entry->image_count == 1u ? " picture, but " : " pictures, but ");
    posting_when_put_channel(&words, &place);
    posting_view_buf_cstr(&words, " needs at least ");
    posting_view_buf_u64(&words, least);
    posting_view_buf_cstr(&words, entry->state == EDITORIAL_POST_DRAFT ? ". Add pictures with edit, then approve it."
                                  : ". Withdraw it, add pictures with edit, then approve it again.");
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_TOO_FEW_PICTURES, &words);
}
