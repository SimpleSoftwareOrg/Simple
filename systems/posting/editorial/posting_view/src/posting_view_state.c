#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static pub_marks_books pub_books(const posting_view_facts *facts) {
    return (pub_marks_books){.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
}

static void put_service_has_no(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    int64_t found_utc = 0;
    (void)pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, &found_utc);
    posting_answer_lines_put_service_gone(buf, facts->content, found_utc);
}

static bool put_gone(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const pub_marks_books books = pub_books(facts);
    uint8_t kind = pub_marks_gone_word_kind(&books, rec);
    if (kind == PUB_MARKS_WORD_STORED) return false;
    if (kind == PUB_MARKS_WORD_GONE_SERVICE) put_service_has_no(buf, facts, rec);
    else posting_answer_lines_put_gone(buf, message_number_shown(publications_remote_id(facts->pubs, rec)),
                                       kind == PUB_MARKS_WORD_TYPED_UNSEEN);
    return true;
}

static void put_left_typed(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const pub_marks_books books = pub_books(facts);
    posting_answer_lines_put_left_typed(buf, message_number_shown(publications_remote_id(facts->pubs, rec)),
                                        pub_marks_was_not_found(&books, rec));
}

static void put_left_of_post(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const pub_marks_books books = pub_books(facts);
    uint32_t total = publications_count(facts->pubs);
    const char *words = "";
    for (uint32_t index = 0; index < total; index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (rec == NULL || memcmp(rec->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!pub_marks_message_is_there(&books, rec)) continue;
        if (pub_marks_is_typed(&books, rec)) {
            put_left_typed(buf, facts, rec);
            return;
        }
        words = pub_marks_left_words(&books, rec);
        if (!pub_follow_deletion_lost(facts->follow, rec->pub_id, rec->channel)) break;
    }
    posting_view_buf_cstr(buf, words);
}

static const publications_record *sent_revision(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    if (facts->pubs == NULL || !posting_view_facts_pub_id(entry, pub_id)) return NULL;
    return publications_by_id(facts->pubs, pub_id);
}

static void put_what_differs(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_book_pub *online = posting_book_online(facts->content->pubs, post_id);
    posting_answer_lines_put_what_differs(buf, facts->content, online->pub_id);
}

bool posting_view_is_old_version(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *change = sent_revision(facts, entry);
    if (change == NULL || change->due_utc != 0 || change->state != EDITORIAL_PUB_FAILED_STATE) return false;
    return change->actor == EDITORIAL_PUB_ACTOR_PERSON && posting_facts_is_online(facts, entry->post_id);
}

bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead) {
    if (!posting_view_is_old_version(facts, entry)) return false;
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "the old version, the change did not arrive");
    put_what_differs(buf, facts, entry->post_id);
    return true;
}

void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec = sent_revision(facts, entry);
    if (posting_view_missed(facts, entry) != NULL) {
        posting_view_buf_cstr(buf, "missed");
        return;
    }
    if (posting_view_put_old_version(buf, facts, entry, "live with ")) return;
    if (rec != NULL) {
        if (put_gone(buf, facts, rec) || posting_view_append_stopped(buf, facts, rec->pub_id)) return;
        posting_view_buf_cstr(buf, posting_view_pub_state_name(rec->state));
        return;
    }
    posting_view_buf_cstr(buf, posting_view_post_state_name(entry->state));
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE || facts->pubs == NULL) return;
    put_left_of_post(buf, facts, entry->post_id);
}
