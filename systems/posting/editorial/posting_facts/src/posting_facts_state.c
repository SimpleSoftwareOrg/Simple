#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

bool posting_view_is_old_version(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *change = post_known_sent_revision(&books, entry);
    if (change == NULL || change->due_utc != 0 || change->state != EDITORIAL_PUB_FAILED_STATE) return false;
    return change->actor == EDITORIAL_PUB_ACTOR_PERSON && posting_facts_is_online(facts, entry->post_id);
}

void posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead) {
    const post_known_books books = posting_facts_books(facts);
    if (!posting_view_is_old_version(facts, entry)) return;
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "the old version, the change did not arrive");
    post_known_put_what_differs(&books, buf, entry->post_id);
}

void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = post_known_sent_revision(&books, entry);
    const pub_marks_books mark_books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const bool is_missed = post_known_missed_of(&books, entry) != NULL;
    if (is_missed) posting_view_buf_cstr(buf, "missed");
    else posting_view_put_old_version(buf, facts, entry, "live with ");
    if (is_missed || posting_view_is_old_version(facts, entry)) return;
    if (rec != NULL) {
        if (pub_marks_put_gone(buf, &mark_books, facts->content, rec) || post_known_append_stopped(&books, buf, rec->pub_id, facts->now_utc)) return;
        posting_view_buf_cstr(buf, posting_view_pub_state_name(rec->state));
        return;
    }
    posting_view_buf_cstr(buf, posting_view_post_state_name(entry->state));
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE || facts->pubs == NULL) return;
    pub_marks_put_left(buf, &mark_books, entry->post_id);
}
