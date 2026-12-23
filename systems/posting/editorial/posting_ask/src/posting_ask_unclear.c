#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

const uint8_t *posting_ask_unclear_pub(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return resolve_case_unclear(run->facts.follow, run->facts.pubs, post_id, false);
}

bool posting_ask_refuse_lost_change(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint8_t *pub_id = resolve_case_unclear(run->facts.follow, run->facts.pubs, post_id, true);
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (pub_id == NULL) return false;
    resolve_words_change_lost(&words, pub_id);
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_UNCLEAR, &words);
    return true;
}

bool posting_ask_refuse_unclear(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint8_t *pub_id = posting_ask_unclear_pub(run, post_id);
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (pub_id == NULL) return false;
    resolve_words_blocked(&words, "Not changed: ", pub_id);
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_UNCLEAR, &words);
    return true;
}

bool posting_ask_refuse_lost_deletion(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (pub_follow_open_loss(run->facts.follow, run->facts.pubs, post_id) == NULL) return false;
    resolve_words_deletion_lost(&words);
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_UNCLEAR, &words);
    return true;
}

bool posting_ask_match_first(const posting_ask_run *run, const posts_entry *entry) {
    const publications_record *match = pub_follow_open_match(run->facts.follow, run->facts.pubs, entry->post_id, entry->channel);
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (match == NULL) return false;
    resolve_words_match_first(&words, "Not planned: ", match->pub_id);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, &words);
    return true;
}
