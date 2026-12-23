#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static bool is_of_post(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static const uint8_t *unclear_pub(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES], bool is_change) {
    uint32_t count = publications_count(run->facts.pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        if (!is_of_post(record, post_id) || !pub_follow_is_unclear(run->facts.follow, record)) continue;
        if ((record->due_utc == 0) == is_change) return record->pub_id;
    }
    return NULL;
}

const uint8_t *posting_ask_unclear_pub(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return unclear_pub(run, post_id, false);
}

bool posting_ask_refuse_lost_change(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint8_t *pub_id = unclear_pub(run, post_id, true);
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
    const publications_record *lost = pub_follow_open_loss(run->facts.follow, run->facts.pubs, post_id);
    if (lost == NULL) return false;
    resolve_words_deletion_lost(&words, lost->pub_id);
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_UNCLEAR, &words);
    return true;
}
