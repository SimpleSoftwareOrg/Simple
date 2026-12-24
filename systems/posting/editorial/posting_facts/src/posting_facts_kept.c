#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static bool text_is_kept(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool counts_as_online(const posting_view_facts *facts, const publications_record *record, const posts_entry *entry) {
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    if (record == NULL || !pub_follow_left_by_word(&left)) return false;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || pub_follow_withdrawal_stands(facts->follow, record->pub_id, record->channel)) return true;
    return posting_facts_holds_a_new_post(facts, entry);
}

static bool spares_new(const posting_view_facts *facts, const publications_record *left, const posts_entry *entry) {
    const pub_follow_left old = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content}, .entry = entry, .record = left};
    const post_stand stand = posting_facts_stand_of_a_message(facts, entry);
    if (stand.message != left) return pub_follow_left_spares_new(&old);
    if (pub_follow_newer_is_out(facts->follow, facts->pubs, left)) return true;
    return stand.facts.value[POST_STEP_WANTED] == POST_STEP_WANTED_NEWER && stand.facts.value[POST_STEP_EVENT] == POST_STEP_EVENT_AHEAD;
}

static const char *gone_todo(const posting_view_facts *facts, const publications_record *left, const posts_entry *entry) {
    static const char *const TODO[2][2] = {
        {"delete it there by hand, then call resolve with outcome not_online; until then it counts as online",
         "delete the old message there by hand, then call resolve with outcome not_online; do not call withdraw, it takes down the new text"},
        {"look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; until then it"
         " counts as online",
         "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; do not call"
         " withdraw, it takes down the new text"}};
    return TODO[pub_follow_deletion_lost(facts->follow, left->pub_id, left->channel) ? 1 : 0][spares_new(facts, left, entry) ? 1 : 0];
}

static lost_words_step gone_step(const posting_view_facts *facts, const publications_record *left, const posts_entry *entry) {
    return (lost_words_step){.action = "resolve", .pub_id = left->pub_id, .typed_number = posting_facts_typed_number(facts, left->pub_id),
                             .todo = gone_todo(facts, left, entry)};
}

lost_words_step posting_facts_gone_step(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const publications_record *left = publications_by_id(facts->pubs, record->subject);
    if (entry == NULL || !counts_as_online(facts, left, entry)) return (lost_words_step){0};
    return gone_step(facts, left, entry);
}

static bool waits_for_the_deletion(const posting_view_facts *facts, const publications_record *record, const posts_entry *entry) {
    return text_is_kept(entry->state) && pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel);
}

static lost_words_step step_on_its_way(const posting_view_facts *facts, const posts_entry *entry) {
    static const lost_words_step WAITS = {
        .action = "show", .todo = "nothing, the old post may still go out and is deleted first; after that the new text can be planned"};
    posting_content_approval found;
    if (!text_is_kept(entry->state) || !posting_content_approval_of(facts->content, entry->post_id, &found)) return (lost_words_step){0};
    return found.older_live == POSTING_CONTENT_LIVE_LEAVING ? WAITS : (lost_words_step){0};
}

static bool may_change_what_came(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.approve_again != 0 && found.lost_why == POSTING_APPROVAL_OLD_CAME;
}

bool posting_facts_is_being_sent(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry == NULL || text_is_kept(entry->state)) return false;
    return approval_words_is_being_sent(facts->content, entry->post_id, entry->state, entry->revision);
}

lost_words_step posting_facts_kept_step(const posting_view_facts *facts, const posts_entry *entry) {
    static const lost_words_step IS_SENT = {.action = "show", .todo = "nothing, it is being sent right now; wait a minute and look here again"};
    static const lost_words_step WAITS = {.action = "show", .todo = "nothing, the old message is deleted first; after that the new text can be planned"};
    lost_words_step step = step_on_its_way(facts, entry);
    if (posting_facts_is_being_sent(facts, entry)) return IS_SENT;
    uint32_t count = facts->follow == NULL ? 0u : publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (!pub_follow_left_of_post(record, entry)) continue;
        if (counts_as_online(facts, record, entry)) return may_change_what_came(facts, entry) ? step : gone_step(facts, record, entry);
        if (!waits_for_the_deletion(facts, record, entry)) continue;
        step = posting_facts_deletion_needs_person(facts, record) ? gone_step(facts, record, entry) : WAITS;
    }
    return step;
}

lost_words_step posting_facts_deletion_step(const posting_view_facts *facts, const posting_alert_record *record) {
    static const lost_words_step IS_ASKED = {.action = "show", .todo = "nothing, the channel is asked once more to delete it"};
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const publications_record *left = publications_by_id(facts->pubs, record->subject);
    if (entry == NULL || left == NULL || facts->follow == NULL) return (lost_words_step){0};
    if (posting_facts_deletion_needs_person(facts, left)) return gone_step(facts, left, entry);
    if (pub_follow_deletion_waits(facts->follow, record->subject, record->channel)) return IS_ASKED;
    if (pub_follow_deletion_refused(facts->follow, record->subject, record->channel) ||
        pub_follow_deletion_lost(facts->follow, record->subject, record->channel)) return gone_step(facts, left, entry);
    return (lost_words_step){0};
}

lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step kept = posting_facts_kept_step(facts, entry);
    if (kept.action != NULL) return kept;
    return lost_words_settle(facts->content, entry->post_id);
}
