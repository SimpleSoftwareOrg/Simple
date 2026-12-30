#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

bool pub_marks_put_gone(posting_view_buf *buf, const pub_marks_books *books, const posting_content_state *content,
                        const publications_record *rec) {
    uint8_t kind = pub_marks_gone_word_kind(books, rec);
    int64_t found_utc = 0;
    if (kind == PUB_MARKS_WORD_STORED) return false;
    if (kind == PUB_MARKS_WORD_GONE_SERVICE) {
        if (!pub_marks_gone_utc(books->marks, rec->pub_id, rec->channel, &found_utc)) return false;
        posting_answer_lines_put_service_gone(buf, content, found_utc);
        return true;
    }
    posting_answer_lines_put_gone(buf, message_number_shown(publications_remote_id(books->pubs, rec)),
                                  kind == PUB_MARKS_WORD_TYPED_UNSEEN);
    return true;
}

bool pub_marks_put_seen(posting_view_buf *buf, const pub_marks_state *marks, const posting_content_state *content,
                        const publications_record *rec) {
    const pub_marks_record *seen = rec == NULL ? NULL : pub_marks_seen(marks, rec->pub_id, rec->channel);
    if (seen == NULL) return false;
    posting_answer_lines_put_seen_by(buf, content, seen->seen_by, seen->seen_utc);
    return true;
}

void pub_marks_put_left(posting_view_buf *buf, const pub_marks_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t total = publications_count(books->pubs);
    const char *words = "";
    for (uint32_t index = 0; index < total; index++) {
        const publications_record *rec = publications_at(books->pubs, index);
        if (rec == NULL || memcmp(rec->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!pub_marks_message_is_there(books, rec)) continue;
        if (pub_marks_is_typed(books, rec)) {
            posting_answer_lines_put_left_typed(buf, message_number_shown(publications_remote_id(books->pubs, rec)),
                                                pub_marks_was_not_found(books, rec));
            return;
        }
        words = pub_marks_left_words(books, rec);
        if (!pub_follow_deletion_lost(books->follow, rec->pub_id, rec->channel)) break;
    }
    posting_view_buf_cstr(buf, words);
}
