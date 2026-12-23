#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/sent_words/sent_words.h"

static const pub_follow_mark *mark_of(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    return facts->follow == NULL ? NULL : pub_follow_mark_for(facts->follow, pub_id, channel);
}

static bool is_typed(const posting_view_facts *facts, const publications_record *rec) {
    return pub_follow_number_is_typed(facts->pubs, rec);
}

static bool was_not_found(const posting_view_facts *facts, const publications_record *rec) {
    return facts->marks != NULL && pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL);
}

static void put_number(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const core_str_t number = message_number_shown(publications_remote_id(facts->pubs, rec));
    posting_view_buf_plain(buf, number.ptr, number.len);
}

static bool service_has_no(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_mark *mark = mark_of(facts, pub_id, channel);
    if (mark == NULL || mark->state != PUB_FOLLOW_MARK_WITHDRAWN) return false;
    return facts->marks != NULL && pub_marks_service_has_no(facts->marks, pub_id, channel);
}

static void put_service_has_no(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    int64_t found_utc = 0;
    (void)pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, &found_utc);
    posting_view_buf_cstr(buf, "gone, the service no longer has the post, found ");
    approval_words_moment(buf, facts->content, found_utc);
}

static bool put_gone(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state != EDITORIAL_PUB_LIVE_STATE || !was_not_found(facts, rec)) return false;
    if (service_has_no(facts, rec->pub_id, rec->channel)) {
        put_service_has_no(buf, facts, rec);
        return true;
    }
    if (!is_typed(facts, rec)) {
        posting_view_buf_cstr(buf, "gone, the message is no longer on the channel");
        return true;
    }
    posting_view_buf_cstr(buf, "live, but a look did not find message ");
    put_number(buf, facts, rec);
    posting_view_buf_cstr(buf, ", a number typed by hand or found by a look: look on the channel whether this post is online, and call withdraw only"
                               " if it is not");
    return true;
}

static bool message_is_there(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state != EDITORIAL_PUB_LIVE_STATE || mark_of(facts, rec->pub_id, rec->channel) != NULL) return false;
    return is_typed(facts, rec) || !was_not_found(facts, rec);
}

static const char *left_words(const posting_view_facts *facts, const publications_record *rec) {
    return pub_follow_deletion_lost(facts->follow, rec->pub_id, rec->channel)
               ? ", it is not known whether the message is still on the channel" : ", the message is still on the channel";
}

static void put_left_typed(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const core_str_t number = message_number_shown(publications_remote_id(facts->pubs, rec));
    posting_view_buf_cstr(buf, ", as far as Simple knows the message is still on the channel");
    if (was_not_found(facts, rec)) {
        posting_view_buf_cstr(buf, ", but a look did not find message ");
        put_number(buf, facts, rec);
    }
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, "delete it there by hand and call withdraw again");
}

static void put_left_of_post(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t total = publications_count(facts->pubs);
    const char *words = "";
    for (uint32_t index = 0; index < total; index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (rec == NULL || memcmp(rec->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!message_is_there(facts, rec)) continue;
        if (is_typed(facts, rec)) {
            put_left_typed(buf, facts, rec);
            return;
        }
        words = left_words(facts, rec);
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
    sent_words_event event;
    sent_words_read(facts->content, online->pub_id, &event);
    if (event.sent.utc <= 0) posting_view_buf_cstr(buf, "; whether it names the right start and title is not known");
    else if (sent_words_differ(&event)) sent_words_put_old(buf, &event);
    else posting_view_buf_cstr(buf, "; its start and title are right, its text is the old one");
}

bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead) {
    const publications_record *change = sent_revision(facts, entry);
    if (change == NULL || change->due_utc != 0 || change->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (change->actor != EDITORIAL_PUB_ACTOR_PERSON || !posting_facts_is_online(facts, entry->post_id)) return false;
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "the old version, the change did not arrive");
    put_what_differs(buf, facts, entry->post_id);
    return true;
}

const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item) {
    const pub_follow_mark *mark = mark_of(facts, item->pub_id, item->channel);
    const publications_record *record = publications_by_id(facts->pubs, item->pub_id);
    if (service_has_no(facts, item->pub_id, item->channel)) return "gone, the service no longer has the post";
    if (mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN) return "withdrawn";
    if (record != NULL && pub_follow_lost_is_moot(facts->follow, record)) return "withdrawn";
    if (mark != NULL && mark->state == PUB_FOLLOW_MARK_NOT_THIS) return "not online";
    return posting_view_pub_state_name(item->state);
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
