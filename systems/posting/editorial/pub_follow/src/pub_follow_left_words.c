#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

resolve_words_no pub_follow_left_why_clear(const pub_follow_left *item) {
    const publications_record *record = item->record;
    const bool is_wanted = item->entry != NULL && item->entry->state != EDITORIAL_POST_WITHDRAWN_STATE;
    if (record->state == EDITORIAL_PUB_DUE_STATE || record->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return RESOLVE_WORDS_NO_OPEN;
    if (record->state == EDITORIAL_PUB_LIVE_STATE && is_wanted) {
        return pub_follow_deletion_waits(item->facts.follow, record->pub_id, record->channel) ? RESOLVE_WORDS_NO_LEAVING
                                                                                                  : RESOLVE_WORDS_NO_STILL_LIVE;
    }
    if (record->state != EDITORIAL_PUB_WAITS_PERSON_STATE || publications_unclear(record)) return RESOLVE_WORDS_NO_CLEAR;
    return RESOLVE_WORDS_NO_WAITS;
}

void pub_follow_left_name(const publications_book *pubs, const publications_record *record, resolve_words_deletion *told) {
    told->number = message_number_shown(publications_remote_id(pubs, record));
    told->url = publications_url(pubs, record);
}

static bool is_told(const pub_follow_facts *facts, const publications_record *record) {
    if (pub_follow_left_not_asked(facts, record)) return true;
    return pub_follow_left_needs_word(facts, record);
}

static bool is_tried(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record) {
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || !pub_follow_left_not_asked(facts, record);
}

static bool is_not_known(const publications_record *record, pub_follow_hold hold) {
    return record->remote_id_bytes == 0 && record->due_utc != 0 && hold != PUB_FOLLOW_HOLD_CHANNEL;
}

static void tell_what_holds(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record,
                            resolve_words_deletion *told) {
    const pub_follow_hold hold = pub_follow_deletion_hold(facts->pubs, facts->content, record);
    if (pub_follow_left_needs_word(facts, record)) told->gone_pub_id = record->pub_id;
    if (is_not_known(record, hold)) {
        told->is_unknown = 1u;
        return;
    }
    if (hold == PUB_FOLLOW_HOLD_NONE && is_tried(facts, entry, record)) told->is_stuck = 1u;
    if (hold == PUB_FOLLOW_HOLD_TYPED) told->is_typed = 1u;
    if (hold == PUB_FOLLOW_HOLD_CHANNEL) told->is_never = 1u;
    if (hold == PUB_FOLLOW_HOLD_PLACE) told->is_moved = 1u;
    if (hold == PUB_FOLLOW_HOLD_PLACE || hold == PUB_FOLLOW_HOLD_TYPED) pub_follow_left_name(facts->pubs, record, told);
}

static void tell_being_sent(posting_view_buf *buf, const posting_content_state *content, const posts_entry *entry) {
    if (content == NULL || !posting_book_is_being_sent(content->pubs, entry->post_id, 0u)) return;
    posting_view_buf_cstr(buf, buf->used > 0 ? " Wait: it is being sent right now. " : "Wait: it is being sent right now. ");
    posting_view_buf_cstr(buf, sent_place_channel_can(content, entry->channel, EDITORIAL_CHAN_CAN_DELETE)
                                   ? "If it arrives, Simple deletes it, and `alerts` says so if a person has to."
                                   : "If it arrives, it stays there: Simple cannot delete on this channel, and `alerts` asks a person to do it.");
    posting_view_buf_cstr(buf, " If no answer comes, `waiting` asks whether it is online.");
}

void pub_follow_left_tell(posting_view_buf *buf, const pub_follow_facts *facts, const posts_entry *entry) {
    resolve_words_deletion told = {0};
    for (uint32_t index = publications_next_of(facts->pubs, entry->post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(facts->pubs, entry->post_id, index + 1u)) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (pub_follow_left_of_post(record, entry) && is_told(facts, record)) tell_what_holds(facts, entry, record, &told);
    }
    resolve_words_put_deletion(buf, &told);
    tell_being_sent(buf, facts->content, entry);
}

void pub_follow_left_say(posting_view_buf *buf, const pub_follow_left *left) {
    const publications_record *record = left->record;
    resolve_words_old old = {.pub_id = record->pub_id, .is_beside = pub_follow_left_spares_new(left) ? 1u : 0u,
                             .typed_number = pub_follow_typed_number_of(left->facts.pubs, record)};
    if (pub_follow_deletion_lost(left->facts.follow, record->pub_id, record->channel)) old.why = RESOLVE_WORDS_STAY_LOST;
    if (pub_follow_deletion_refused(left->facts.follow, record->pub_id, record->channel)) old.why = RESOLVE_WORDS_STAY_REFUSED;
    resolve_words_stays(buf, &old);
}
