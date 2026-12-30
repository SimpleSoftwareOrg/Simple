#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

static const char *left_pack_words(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t now_utc) {
    const posting_out_pack pack = posting_out_pack_of(books->content, pub_id);
    if (pack == POSTING_OUT_PACK_OLDER) return need_words_older_pack();
    if (pack == POSTING_OUT_PACK_FREE || !post_known_is_ahead(books, posts_find(books->posts, post_id), now_utc)) return NULL;
    return need_words_held_pack();
}

const char *post_known_pack_action(const posting_content_state *content, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    return posting_out_pack_of(content, pub_id) == POSTING_OUT_PACK_FREE ? "manual_posted" : "manual_skip";
}

static void put_left_pack(posting_view_buf *buf, const char *words) {
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", words);
    posting_view_buf_mark_step(buf, "manual_skip");
}

bool post_known_put_left_pack(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record, int64_t now_utc) {
    const char *words;
    if (record->kind != POSTING_ALERT_MANUAL_PACK && record->kind != POSTING_ALERT_PUB_WAIT) return false;
    words = left_pack_words(books, record->subject, record->post_id, now_utc);
    if (words == NULL) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "manual_skip");
    posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", record->subject);
    put_left_pack(buf, words);
    return true;
}

void post_known_put_wait_step(const post_known_books *books, posting_view_buf *buf, const publications_record *rec,
                              const post_known_wait *wait) {
    const char *words = wait->is_pack == 0u ? NULL : left_pack_words(books, rec->pub_id, rec->post_id, wait->now_utc);
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=",
                               words != NULL ? "manual_skip" : posting_view_pub_action_name(rec->state, rec->reason));
    if (words != NULL) put_left_pack(buf, words);
    if (words != NULL || wait->is_pack == 0u) return;
    posting_answer_lines_pack_instruction(buf, post_known_is_ahead(books, posts_find(books->posts, rec->post_id), wait->now_utc));
}

const char *post_known_over_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t phase) {
    const char *words = missed_words_over(phase);
    if (words == NULL || !posting_out_has_open_pack(books->content, post_id)) return words;
    return "only the older text in its pack is left, its row in waiting says what to do";
}
