#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

approval_words_post posting_ask_words_post(const posting_ask_run *run, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    return (approval_words_post){.content = run->facts.content, .post_id = entry->post_id, .event_id = entry->event_id,
                                 .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                 .channel = entry->channel, .state = entry->state, .reason = entry->reason,
                                 .next = pub_follow_next_change(&facts, entry->post_id, entry->channel)};
}

bool posting_ask_put_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead, posting_view_buf *words) {
    approval_words_post post = posting_ask_words_post(run, entry);
    post.for_send = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
    return approval_words_refuse(words, &post, lead, &run->scratch->approval);
}

bool posting_ask_say_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (!posting_ask_put_approval(run, entry, lead, &words)) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_APPROVAL_REFUSED, &words);
    return true;
}
