#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

approval_words_post posting_ask_words_post_of(const posting_ask_facts *facts, const posts_entry *entry) {
    const pub_follow_facts follow = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content};
    const approval_words_post post = {.content = facts->content, .post_id = entry->post_id, .event_id = entry->event_id,
                                .channel_name = drafting_channel_name(facts->drafting, entry->channel),
                                .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                .channel = entry->channel, .state = entry->state, .reason = entry->reason,
                                .next = pub_follow_next_change(&follow, entry->post_id, entry->channel)};
    return post;
}

correct_words_case posting_ask_correction_of(const posting_ask_facts *facts, const posts_entry *entry) {
    const publications_record *online = pub_follow_online_of(facts->pubs, facts->content, entry);
    correct_words_case item = {.post = posting_ask_words_post_of(facts, entry)};
    item.typed = entry->state == EDITORIAL_POST_WITHDRAWN_STATE
                     ? pub_follow_typed_number(facts->follow, facts->pubs, entry->post_id) : item.post.next.typed;
    if (online == NULL) return item;
    item.message = pub_follow_change_hold(facts->pubs, facts->content, online) == PUB_FOLLOW_HOLD_NONE
                       ? CORRECT_WORDS_CHANGEABLE : CORRECT_WORDS_FIXED;
    if (pub_marks_gone_utc(facts->marks, online->pub_id, online->channel, NULL)) item.message = CORRECT_WORDS_GONE;
    return item;
}

uint8_t posting_ask_may_edit_flag(const posting_ask_run *run, const posts_entry *entry) {
    const correct_words_case corr = posting_ask_correction_of(&run->facts, entry);
    return correct_words_edit_is_open(&corr) ? 1u : 0u;
}

bool posting_ask_correction_lost_of(const posting_ask_facts *facts, const posting_content_approval *approval,
                                    const posts_entry *entry) {
    const correct_words_case item = posting_ask_correction_of(facts, entry);
    return approval->edits_live != 0 && item.message == CORRECT_WORDS_GONE;
}

bool posting_ask_say_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const correct_words_case item = posting_ask_correction_of(&run->facts, entry);
    if (posting_ask_correction_lost_of(&run->facts, &run->scratch->gate.approval, entry)) {
        correct_words_why_not(&words, &item);
    } else {
        approval_words_post post = posting_ask_judge(run, entry)->post;
        post.for_send = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
        if (!approval_words_refuse(&words, &post, lead, &run->scratch->gate.approval)) return false;
    }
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
    if (run->facts.content == NULL || posting_content_approval_of(run->facts.content, entry->post_id, &run->scratch->gate.approval)) return false;
    return is_online(run, entry->post_id) && posting_ask_say_approval(run, entry, lead);
}
