#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

static bool goes_by_itself(const posting_view_facts *facts, const publications_record *rec) {
    return pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
}

static bool asks_for_nothing(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_held_deletion(&books, rec, facts->now_utc) == CHANGE_HELD_PAUSED && goes_by_itself(facts, rec);
}

bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_held_deletion(&books, rec, facts->now_utc) != CHANGE_HELD_NOT && !asks_for_nothing(facts, rec);
}

void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const posting_answer_lines_leaving_wait wait = {.pub_id = rec->pub_id,
                                                    .channel = rec->channel,
                                                    .why = post_known_held_deletion(&books, rec, facts->now_utc),
                                                    .asks_nothing = asks_for_nothing(facts, rec) ? 1u : 0u,
                                                    .goes_alone = goes_by_itself(facts, rec) ? 1u : 0u};
    buf->shut = posting_facts_send_gate(facts, rec->channel);
    posting_facts_mark_unread(buf, facts, rec->channel);
    posting_answer_lines_leaving_notice(buf, &wait);
    buf->shut = 0u;
    posting_view_buf_drop_unread(buf);
}
