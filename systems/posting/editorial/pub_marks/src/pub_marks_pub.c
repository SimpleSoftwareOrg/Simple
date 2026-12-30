#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/src/pub_marks_internal.h"

static const pub_follow_mark *pub_marks_mark_of(const pub_marks_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                uint8_t channel) {
    if (books == NULL || books->follow == NULL || pub_id == NULL) return NULL;
    return pub_follow_mark_for(books->follow, pub_id, channel);
}

bool pub_marks_is_typed(const pub_marks_books *books, const publications_record *record) {
    return books != NULL && record != NULL && pub_follow_number_is_typed(books->pubs, record);
}

bool pub_marks_was_not_found(const pub_marks_books *books, const publications_record *record) {
    return books != NULL && record != NULL && books->marks != NULL &&
           pub_marks_gone_utc(books->marks, record->pub_id, record->channel, NULL);
}

bool pub_marks_pub_service_has_no(const pub_marks_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                  uint8_t channel) {
    const pub_follow_mark *mark = pub_marks_mark_of(books, pub_id, channel);
    if (mark == NULL || mark->state != PUB_FOLLOW_MARK_WITHDRAWN) return false;
    return books->marks != NULL && pub_marks_service_has_no(books->marks, pub_id, channel);
}

bool pub_marks_message_is_there(const pub_marks_books *books, const publications_record *record) {
    if (books == NULL || record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (pub_marks_mark_of(books, record->pub_id, record->channel) != NULL) return false;
    return pub_marks_is_typed(books, record) || !pub_marks_was_not_found(books, record);
}

const char *pub_marks_left_words(const pub_marks_books *books, const publications_record *record) {
    if (books == NULL || record == NULL) return ", the message is still on the channel";
    return pub_follow_deletion_lost(books->follow, record->pub_id, record->channel)
               ? ", it is not known whether the message is still on the channel"
               : ", the message is still on the channel";
}

uint8_t pub_marks_pub_word_kind(const pub_marks_books *books, const publications_channel_view *item) {
    const pub_follow_mark *mark;
    const publications_record *record;
    if (books == NULL || item == NULL) return PUB_MARKS_WORD_STORED;
    if (pub_marks_pub_service_has_no(books, item->pub_id, item->channel)) return PUB_MARKS_WORD_GONE_SERVICE;
    mark = pub_marks_mark_of(books, item->pub_id, item->channel);
    if (mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN) return PUB_MARKS_WORD_WITHDRAWN;
    record = books->pubs == NULL ? NULL : publications_by_id(books->pubs, item->pub_id);
    if (record != NULL && pub_follow_lost_is_moot(books->follow, record)) return PUB_MARKS_WORD_WITHDRAWN;
    return PUB_MARKS_WORD_STORED;
}

uint8_t pub_marks_gone_word_kind(const pub_marks_books *books, const publications_record *record) {
    if (books == NULL || record == NULL) return PUB_MARKS_WORD_STORED;
    if (record->state != EDITORIAL_PUB_LIVE_STATE || !pub_marks_was_not_found(books, record)) {
        return PUB_MARKS_WORD_STORED;
    }
    if (pub_marks_pub_service_has_no(books, record->pub_id, record->channel)) return PUB_MARKS_WORD_GONE_SERVICE;
    return pub_marks_is_typed(books, record) ? PUB_MARKS_WORD_TYPED_UNSEEN : PUB_MARKS_WORD_GONE_CHANNEL;
}

uint8_t pub_marks_missing_kind(const pub_marks_books *books, const publications_record *record) {
    uint8_t kind = pub_marks_gone_word_kind(books, record);
    if (kind == PUB_MARKS_WORD_GONE_SERVICE) return kind;
    if (kind != PUB_MARKS_WORD_GONE_CHANNEL) return PUB_MARKS_WORD_STORED;
    if (pub_follow_deletion_waits(books->follow, record->pub_id, record->channel)) return PUB_MARKS_WORD_STORED;
    return pub_marks_mark_of(books, record->pub_id, record->channel) == NULL ? kind : PUB_MARKS_WORD_STORED;
}

const char *pub_marks_pub_word(const pub_marks_books *books, const publications_channel_view *item) {
    uint8_t kind = pub_marks_pub_word_kind(books, item);
    if (kind == PUB_MARKS_WORD_GONE_SERVICE) return "gone, the service no longer has the post";
    if (kind == PUB_MARKS_WORD_WITHDRAWN) return "withdrawn";
    return posting_view_pub_state_name(item != NULL ? item->state : 0u);
}
