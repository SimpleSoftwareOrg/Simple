#include <string.h>

#include "systems/posting/editorial/resolve_case/resolve_case.h"

bool resolve_case_is_match(const pub_follow_state *follow, const publications_record *record) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->is_number_found == 0) return false;
    return pub_follow_mark_for(follow, record->pub_id, record->channel) == NULL;
}

bool resolve_case_new_text_waits(const posts_entry *entry, const publications_record *record) {
    if (entry == NULL || entry->revision == record->revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool resolve_case_is_behind(const posts_entry *entry, const publications_record *record) {
    if (entry == NULL) return true;
    if (resolve_case_new_text_waits(entry, record)) return false;
    return entry->revision != record->revision || entry->state == EDITORIAL_POST_STALE_STATE;
}

uint8_t resolve_case_next_step(const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_DRAFT) return RESOLVE_WORDS_NEXT_APPROVE;
    return entry->state == EDITORIAL_POST_STALE_STATE ? RESOLVE_WORDS_NEXT_EDIT : RESOLVE_WORDS_NEXT_NONE;
}

resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode) {
    if (words->is_edit != 0) return RESOLVE_WORDS_NO_EDIT_AGAIN;
    if (mode != EDITORIAL_MODE_API) return RESOLVE_WORDS_NO_DESK_AGAIN;
    if (words->is_withdrawn != 0) return RESOLVE_WORDS_NO_WITHDRAWN;
    return words->is_newer != 0 ? RESOLVE_WORDS_NO_NEWER : RESOLVE_WORDS_NO_CLEAR;
}

const uint8_t *resolve_case_unclear(const pub_follow_state *follow, const publications_book *pubs, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                    bool is_change) {
    uint32_t count = publications_count(pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(pubs, index);
        if (record == NULL || memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!pub_follow_is_unclear(follow, record)) continue;
        if ((record->due_utc == 0) == is_change) return record->pub_id;
    }
    return NULL;
}
