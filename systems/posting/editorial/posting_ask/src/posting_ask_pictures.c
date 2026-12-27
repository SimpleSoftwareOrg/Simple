#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

posting_when_place posting_ask_place_of(const posting_ask_facts *facts, const posts_entry *entry) {
    return (posting_when_place){.title = drafting_event_title(facts->drafting, entry->event_id),
                                .channel_name = drafting_channel_name(facts->drafting, entry->channel),
                                .channel = entry->channel,
                                .mode = schedule_channel_mode(facts->schedule, entry->channel),
                                .goes_nowhere = posting_content_goes_nowhere(facts->content, entry->post_id) ? 1u : 0u};
}

void posting_ask_refuse_pictures(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    if (entry == NULL) return;
    const posting_when_place place = posting_ask_place_of(&run->facts, entry);
    if (need_words_refuse_entry(&words, run->facts.content, entry, &place)) {
        posting_ask_refuse_saying(run, post_id, POSTING_REASON_TOO_FEW_PICTURES, &words);
    }
}
