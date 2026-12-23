#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"

void pub_follow_left_name(const publications_book *pubs, const publications_record *record, resolve_words_deletion *told) {
    told->number = message_number_shown(publications_remote_id(pubs, record));
    told->url = publications_url(pubs, record);
}

static void tell_what_holds(const pub_follow_facts *facts, const publications_record *record, resolve_words_deletion *told) {
    const pub_follow_hold hold = pub_follow_deletion_hold(facts->pubs, facts->content, record);
    if (record->remote_id_bytes == 0 && record->due_utc != 0 && hold != PUB_FOLLOW_HOLD_CHANNEL) {
        told->is_unknown = 1u;
        return;
    }
    if (hold == PUB_FOLLOW_HOLD_TYPED) told->is_typed = 1u;
    if (hold == PUB_FOLLOW_HOLD_CHANNEL) told->is_never = 1u;
    if (hold == PUB_FOLLOW_HOLD_PLACE) told->is_moved = 1u;
    if (hold == PUB_FOLLOW_HOLD_PLACE || hold == PUB_FOLLOW_HOLD_TYPED) pub_follow_left_name(facts->pubs, record, told);
}

void pub_follow_left_tell(posting_view_buf *buf, const pub_follow_facts *facts, const posts_entry *entry) {
    resolve_words_deletion told = {0};
    uint32_t count = publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (pub_follow_left_of_post(record, entry) && pub_follow_left_not_asked(facts, record)) tell_what_holds(facts, record, &told);
    }
    resolve_words_put_deletion(buf, &told);
}

void pub_follow_left_say(posting_view_buf *buf, const pub_follow_left *left) {
    const publications_record *record = left->record;
    resolve_words_old old = {.typed_number = pub_follow_typed_number_of(left->facts.pubs, record)};
    if (pub_follow_deletion_lost(left->facts.follow, record->pub_id, record->channel)) old.why = RESOLVE_WORDS_STAY_LOST;
    if (pub_follow_deletion_refused(left->facts.follow, record->pub_id, record->channel)) old.why = RESOLVE_WORDS_STAY_REFUSED;
    if (pub_follow_left_spares_new(left)) old.beside_pub_id = record->pub_id;
    resolve_words_stays(buf, &old);
}
