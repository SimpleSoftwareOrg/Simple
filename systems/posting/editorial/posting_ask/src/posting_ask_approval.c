#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

approval_words_post posting_ask_words_post(const posting_ask_run *run, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    return (approval_words_post){.content = run->facts.content, .post_id = entry->post_id, .event_id = entry->event_id,
                                 .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                 .channel = entry->channel, .state = entry->state, .reason = entry->reason,
                                 .next = pub_follow_next_change(&facts, entry->post_id, entry->channel)};
}

const publications_record *posting_ask_online(const posting_ask_run *run, const posts_entry *entry) {
    const posting_book_pub *online = posting_book_online(run->facts.content->pubs, entry->post_id);
    if (online == NULL || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return NULL;
    return publications_by_id(run->facts.pubs, online->pub_id);
}

correct_words_case posting_ask_correction(const posting_ask_run *run, const posts_entry *entry) {
    const publications_record *online = posting_ask_online(run, entry);
    correct_words_case item = {.post = posting_ask_words_post(run, entry)};
    item.typed = entry->state == EDITORIAL_POST_WITHDRAWN_STATE
                     ? pub_follow_typed_number(run->facts.follow, run->facts.pubs, entry->post_id) : item.post.next.typed;
    if (online == NULL) return item;
    item.message = pub_follow_change_hold(run->facts.pubs, run->facts.content, online) == PUB_FOLLOW_HOLD_NONE
                       ? CORRECT_WORDS_CHANGEABLE : CORRECT_WORDS_FIXED;
    if (pub_marks_gone_utc(run->facts.marks, online->pub_id, online->channel, NULL)) item.message = CORRECT_WORDS_GONE;
    return item;
}

bool posting_ask_edit_is_open(const posting_ask_run *run, const posts_entry *entry) {
    const correct_words_case item = posting_ask_correction(run, entry);
    return correct_words_edit_is_open(&item);
}

bool posting_ask_put_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead, posting_view_buf *words) {
    approval_words_post post = posting_ask_words_post(run, entry);
    post.for_send = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
    return approval_words_refuse(words, &post, lead, &run->scratch->approval);
}

bool posting_ask_correction_is_lost(const posting_ask_run *run, const posts_entry *entry) {
    const correct_words_case item = posting_ask_correction(run, entry);
    return run->scratch->approval.edits_live != 0 && item.message == CORRECT_WORDS_GONE;
}

bool posting_ask_say_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const correct_words_case item = posting_ask_correction(run, entry);
    if (posting_ask_correction_is_lost(run, entry)) correct_words_why_not(&words, &item);
    else if (!posting_ask_put_approval(run, entry, lead, &words)) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_APPROVAL_REFUSED, &words);
    return true;
}

static bool is_online(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t count = publications_count(run->facts.pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool posting_ask_refuse_out_of_reach(const posting_ask_run *run, const posts_entry *entry, const char *lead) {
    if (run->facts.content == NULL || posting_content_approval_of(run->facts.content, entry->post_id, &run->scratch->approval)) return false;
    return is_online(run, entry->post_id) && posting_ask_say_approval(run, entry, lead);
}
