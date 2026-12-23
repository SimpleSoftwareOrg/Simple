#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_missed[entry - facts->posts->entries] != 0;
}

static void format_wait_head(posting_view_buf *buf, uint32_t revision, uint8_t channel, const char *state) {
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " state=");
    posting_view_buf_cstr(buf, state);
}

static void format_wait_ids(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_id(buf, "pub ", pub_id);
    posting_view_buf_id(buf, " post=", post_id);
}

static void format_wait_missed(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    if (missed == NULL) return;
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "");
    posting_view_append_missed(buf, facts, missed);
    posting_view_put_alert_action(buf, facts, missed);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_post(const posting_view_facts *facts, const posts_entry *entry, int64_t stamp_us,
                             posting_view_buf *buf) {
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_view_buf_cstr(buf, " ts=");
    posting_view_buf_i64(buf, stamp_us / 1000000);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, lost_words_next(facts->content, entry->post_id, entry->state).action);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub_reason(posting_view_buf *buf, const publications_book *pubs,
                                   const publications_record *rec) {
    core_str_t note;
    if (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE || rec->reason != EDITORIAL_WAIT_DESK_CONTENT) return;
    note = publications_text(pubs, rec);
    posting_view_buf_cstr(buf, " reason=desk_content");
    if (note.len > 0u && note.ptr != NULL) {
        posting_view_buf_cstr(buf, " (");
        posting_view_buf_plain(buf, note.ptr, note.len);
        posting_view_buf_raw(buf, ")", 1u);
    }
}

static void format_wait_stopped(const posting_view_facts *facts, const publications_record *rec,
                                posting_view_buf *buf) {
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, "");
    (void)posting_view_append_stopped(buf, facts, rec->pub_id);
    posting_view_buf_cstr(buf, " action=switch_set channel=");
    posting_view_buf_u64(buf, rec->channel);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub(const posting_view_facts *facts, const publications_record *rec,
                            posting_view_buf *buf) {
    if (posting_view_pub_stopped(facts, rec->pub_id)) {
        format_wait_stopped(facts, rec, buf);
        return;
    }
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, posting_view_pub_state_name(rec->state));
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_view_pub_action_name(rec->state, rec->reason));
    format_wait_pub_reason(buf, facts->pubs, rec);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_held(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(facts, entry, &counts) ||
        !posting_view_facts_pub_id(entry, pub_id)) return;
    format_wait_ids(buf, pub_id, entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "held");
    posting_view_buf_cstr(buf, " action=approve reason=");
    posting_view_append_held_reason(buf, &counts);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_view_wait_key *item, posting_view_buf *buf) {
    if (item->is_pub == 0u && posting_view_is_missed_post(facts, &facts->posts->entries[item->slot])) {
        format_wait_missed(facts, &facts->posts->entries[item->slot], buf);
        return;
    }
    if (item->is_pub == 0u) {
        format_wait_post(facts, &facts->posts->entries[item->slot], item->stamp_us, buf);
        return;
    }
    if (item->is_pub == 2u) {
        format_wait_held(facts, &facts->posts->entries[item->slot], buf);
        return;
    }
    format_wait_pub(facts, &facts->pubs->records[item->slot], buf);
}
