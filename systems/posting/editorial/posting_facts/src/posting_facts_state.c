#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static const publications_record *sent_revision(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return facts->pubs == NULL ? NULL : posting_facts_own_pub(facts, entry);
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
    const pub_marks_books books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    if (posting_view_missed(facts, entry) != NULL) {
        posting_view_buf_cstr(buf, "missed");
        return;
    }
    if (posting_view_put_old_version(buf, facts, entry, "live with ")) return;
    if (rec != NULL) {
        if (pub_marks_put_gone(buf, &books, facts->content, rec) || posting_view_append_stopped(buf, facts, rec->pub_id)) return;
        posting_view_buf_cstr(buf, posting_view_pub_state_name(rec->state));
        return;
    }
    posting_view_buf_cstr(buf, posting_view_post_state_name(entry->state));
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE || facts->pubs == NULL) return;
    pub_marks_put_left(buf, &books, entry->post_id);
}
