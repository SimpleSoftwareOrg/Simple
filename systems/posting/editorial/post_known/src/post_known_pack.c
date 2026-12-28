#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

static void put_older_pack(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", need_words_older_pack());
    posting_view_buf_mark_step(buf, "manual_skip");
}

bool post_known_put_older_pack(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_MANUAL_PACK && record->kind != POSTING_ALERT_PUB_WAIT) return false;
    if (!posting_out_is_older_pack(books->content, record->subject)) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "manual_skip");
    posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", record->subject);
    put_older_pack(buf);
    return true;
}

void post_known_put_wait_step(const post_known_books *books, posting_view_buf *buf, const publications_record *rec,
                              const post_known_wait *wait) {
    const bool is_older = wait->is_pack != 0u && posting_out_is_older_pack(books->content, rec->pub_id);
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=",
                               is_older ? "manual_skip" : posting_view_pub_action_name(rec->state, rec->reason));
    if (is_older) {
        put_older_pack(buf);
        return;
    }
    if (wait->is_pack == 0u) return;
    posting_answer_lines_pack_instruction(buf, post_known_is_ahead(books, posts_find(books->posts, rec->post_id), wait->now_utc));
}

const char *post_known_over_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t phase) {
    const char *words = missed_words_over(phase);
    if (words == NULL || !posting_out_has_open_pack(books->content, post_id)) return words;
    return "only the older text in its pack is left, its row in waiting says what to do";
}
