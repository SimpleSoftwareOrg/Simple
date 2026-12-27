#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { POSTING_FACTS_SEEN_ROWS = 5 };

static bool is_seen_by_person(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_is_live_still(&books, rec, facts->now_utc) && pub_marks_seen(facts->marks, rec->pub_id, rec->channel) != NULL;
}

static bool is_unseen(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    if (!post_known_is_live_still(&books, rec, facts->now_utc) || rec->confirmed != 0u || is_seen_by_person(facts, rec)) return false;
    return !pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL);
}

void posting_facts_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = publications_by_id(facts->pubs, item->pub_id);
    posting_content_channel found;
    if (!post_known_looks_at(&books, item->channel, &found)) return;
    posting_answer_lines_put_seen(buf, item->confirmed, is_unseen(facts, rec), found.desc.service == CHANNELS_SERVICE_BUSINESS);
    if (!is_seen_by_person(facts, rec)) return;
    posting_view_buf_cstr(buf, " note=");
    (void)pub_marks_put_seen(buf, facts->marks, facts->content, rec);
}

static uint32_t put_person_rows(posting_view_buf *buf, const posting_view_facts *facts) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < publications_count(facts->pubs); index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (!is_seen_by_person(facts, rec)) continue;
        total += 1u;
        if (total > POSTING_FACTS_SEEN_ROWS) continue;
        posting_answer_lines_put_seen_post(buf, rec->post_id, rec->channel);
        (void)pub_marks_put_seen(buf, facts->marks, facts->content, rec);
        posting_view_buf_cstr(buf, "\n");
    }
    return total;
}

void posting_facts_put_unseen(posting_view_buf *buf, const posting_view_facts *facts) {
    const post_known_books books = posting_facts_books(facts);
    uint32_t total = 0;
    uint32_t reviewed = 0;
    for (uint32_t index = 0; index < publications_count(facts->pubs); index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        posting_content_channel found;
        if (!is_unseen(facts, rec) || !post_known_looks_at(&books, rec->channel, &found)) continue;
        total += 1u;
        if (found.desc.service == CHANNELS_SERVICE_BUSINESS) reviewed += 1u;
    }
    posting_answer_lines_put_unseen(buf, total, reviewed);
    posting_answer_lines_put_seen_more(buf, put_person_rows(buf, facts), POSTING_FACTS_SEEN_ROWS);
}
