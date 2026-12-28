#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

bool posting_facts_is_too_long(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    goes_out_facts goes = {.content = facts->content, .rules = facts->rules, .refuses = rules_refuse_text};
    goes_out_plan plan = {0};
    if (entry == NULL || facts->content == NULL || facts->pubs == NULL) return false;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    goes.held = (change_held_facts){.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    plan = (goes_out_plan){.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel};
    return post_known_is_too_long(&books, entry) && goes_out_when_open(&goes, &plan) == GOES_OUT_TOO_LONG;
}

static lost_words_step long_step(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_is_online(facts, entry->post_id)) {
        return (lost_words_step){.action = "edit", .sends = POSTING_SENDS, .todo = "call edit with a shorter text, then approve it"};
    }
    return posting_answer_lines_too_long_step(entry->state);
}

static void put_long_reason(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    answer_words_item item = {0};
    const lost_words_step step = long_step(facts, entry);
    posting_answer_lines_fill_too_long(facts->content, entry, posts_text_of(facts->posts, entry->post_id), &item);
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", posting_answer_lines_too_long_why());
    posting_view_buf_cstr(buf, ": ");
    posting_view_buf_u64(buf, item.count);
    posting_view_buf_cstr(buf, " characters, the channel takes ");
    posting_view_buf_u64(buf, item.most);
    posting_answer_lines_put_step(buf, &step, entry->post_id);
}

static void put_long_head(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                          const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const posting_answer_lines_wait_head head = {.pub_id = rec == NULL ? NULL : rec->pub_id, .post_id = entry->post_id,
        .revision = entry->revision, .channel = entry->channel,
        .state = rec == NULL ? posting_view_post_state_name(entry->state) : ""};
    posting_answer_lines_put_wait_head(buf, &head);
    if (rec == NULL) return;
    if (rec->state == EDITORIAL_PUB_FAILED_STATE || !post_known_append_stopped(&books, buf, rec->pub_id, facts->now_utc)) {
        posting_view_buf_cstr(buf, posting_view_pub_state_name(rec->state));
    }
}

void posting_facts_put_long_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                const publications_record *rec) {
    put_long_head(buf, facts, entry, rec);
    put_long_reason(buf, facts, entry);
    if (rec == NULL && entry->state == EDITORIAL_POST_SCHEDULED_STATE) posting_facts_stands(buf, facts, entry, STANDS_NOW_WHERE);
    posting_facts_put_wait_tail(buf, facts, entry);
}
