#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

approval_words_post posting_ask_words_post(const posting_ask_run *run, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    const approval_words_post post = {.content = run->facts.content, .post_id = entry->post_id, .event_id = entry->event_id,
                                .channel_name = drafting_channel_name(run->facts.drafting, entry->channel),
                                .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                .channel = entry->channel, .state = entry->state, .reason = entry->reason,
                                .next = pub_follow_next_change(&facts, entry->post_id, entry->channel)};
    return post;
}

correct_words_case posting_ask_correction(const posting_ask_run *run, const posts_entry *entry) {
    const publications_record *online = pub_follow_online_of(run->facts.pubs, run->facts.content, entry);
    correct_words_case item = {.post = posting_ask_words_post(run, entry)};
    item.typed = entry->state == EDITORIAL_POST_WITHDRAWN_STATE
                     ? pub_follow_typed_number(run->facts.follow, run->facts.pubs, entry->post_id) : item.post.next.typed;
    if (online == NULL) return item;
    item.message = pub_follow_change_hold(run->facts.pubs, run->facts.content, online) == PUB_FOLLOW_HOLD_NONE
                       ? CORRECT_WORDS_CHANGEABLE : CORRECT_WORDS_FIXED;
    if (pub_marks_gone_utc(run->facts.marks, online->pub_id, online->channel, NULL)) item.message = CORRECT_WORDS_GONE;
    return item;
}

bool posting_ask_is_being_sent(const posting_ask_run *run, const posts_entry *entry) {
    return approval_words_is_being_sent(run->facts.content, entry->post_id, entry->state, entry->revision);
}

bool posting_ask_edit_is_open(const posting_ask_run *run, const posts_entry *entry) {
    const correct_words_case item = posting_ask_correction(run, entry);
    return correct_words_edit_is_open(&item);
}

bool posting_ask_may_plan(const posting_ask_run *run, const posts_entry *entry) {
    const approval_words_post post = posting_ask_words_post(run, entry);
    return approval_words_may_plan(&post, &run->scratch->approval);
}

bool posting_ask_event_hidden(const posting_ask_run *run, const posts_entry *entry) {
    const approval_words_post post = posting_ask_words_post(run, entry);
    return approval_words_event_hidden(&post);
}

bool posting_ask_put_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead, posting_view_buf *words) {
    approval_words_post post = posting_ask_judge(run, entry)->post;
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

posting_lines_moved posting_ask_moved(const posting_ask_run *run, const posts_entry *entry, const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    return approval_words_sheet_moved(&posting_ask_judge(run, entry)->post, &run->scratch->approval, asked);
}

void posting_ask_refuse_day(const posting_ask_run *run, const posting_request_pair *pair) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const posting_when_moment then = schedule_choice_day(approval_words_sheet_day(pair->content_hash));
    if (run->scratch->after.due.utc != 0 && then.is_local != 0) approval_words_other_day(&words, &run->scratch->after.due, &then);
    else posting_view_buf_cstr(&words, posting_view_reason_text(POSTING_REASON_DAY_CHANGED));
    posting_ask_refuse_saying(run, pair->post_id, POSTING_REASON_DAY_CHANGED, &words);
}

void posting_ask_refuse_place(const posting_ask_run *run, const posting_request_pair *pair) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    posting_lines_moved moved;
    if (entry == NULL) return;
    moved = posting_ask_moved(run, entry, pair->content_hash);
    posting_view_buf_cstr(&words, posting_view_reason_text(POSTING_REASON_PLACE_CHANGED));
    posting_lines_put_moved(&words, &moved, drafting_channel_name(run->facts.drafting, entry->channel));
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_PLACE_CHANGED, &words);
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
