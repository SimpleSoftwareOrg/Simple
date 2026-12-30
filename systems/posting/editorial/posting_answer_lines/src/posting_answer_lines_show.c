#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
#include "systems/posting/shared/posting_book/posting_book.h"

static bool posting_answer_lines_is_by_person(const posts_entry *entry) {
    return entry->origin == EDITORIAL_ORIGIN_PERSON && entry->editor != 0;
}

static void posting_answer_lines_put_moment(posting_view_buf *buf, const posting_content_state *content,
                                            const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    posting_view_buf_cstr(buf, " on ");
    approval_words_moment(buf, content, posting_view_utc(entry->updated_us));
}

static bool posting_answer_lines_is_online(const posting_content_state *content, const posts_entry *entry) {
    const posting_book_pub *online = posting_book_online(content->pubs, entry->post_id);
    return online != NULL && online->revision == entry->revision;
}

void posting_answer_lines_put_written(posting_view_buf *buf, const posting_content_state *content,
                                      const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_DRAFT || !posting_answer_lines_is_by_person(entry)) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_WRITTEN, "written: ", "by person ");
    posting_view_buf_u64(buf, entry->editor);
    posting_answer_lines_put_moment(buf, content, entry);
    posting_lines_put_row_end(buf);
}

void posting_answer_lines_put_replaced(posting_view_buf *buf, const posting_content_state *content,
                                       const posts_state *posts, const editorial_posting_answered *answer) {
    const posts_entry *entry = posts_find(posts, answer->post_id);
    core_str_t text;
    if (entry == NULL || entry->revision >= answer->revision || !posting_answer_lines_is_by_person(entry)) return;
    if (posting_answer_lines_is_online(content, entry)) return;
    text = posts_text_of(posts, entry->post_id);
    if (text.len != entry->text_bytes || text.len == 0u) return;
    posting_view_buf_cstr(buf, "replaced: this new text takes the place of the one that person ");
    posting_view_buf_u64(buf, entry->editor);
    posting_view_buf_cstr(buf, " wrote");
    posting_answer_lines_put_moment(buf, content, entry);
    posting_view_buf_cstr(buf, "\nold ");
    answer_words_text(buf, text, entry->text_bytes);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_put_show_head(posting_view_buf *buf, const posts_entry *entry) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, "post: ");
    posting_view_buf_hex(buf, entry->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "\nevent: ");
    posting_view_buf_hex(buf, entry->event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "\nchannel: ");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, "\nlang: ");
    posting_view_buf_plain(buf, entry->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_cstr(buf, "\nrevision: ");
    posting_view_buf_u64(buf, entry->revision);
    posting_view_buf_part(buf, POSTING_PART_STATE, "\nstate: ");
}

void posting_answer_lines_put_wanted_again(posting_view_buf *buf, const posting_content_state *content,
                                           int64_t since_us, uint8_t withdrawn_for) {
    const char *lead = withdrawn_for == EDITORIAL_FOLLOW_ALERT_PERSON
                           ? "this post was withdrawn and"
                           : "this post was to be taken down and";
    if (since_us == 0) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_ONLINE, "online: ", lead);
    posting_view_buf_cstr(buf, " is wanted again since the text approved on ");
    approval_words_moment(buf, content, posting_view_utc(since_us));
    posting_view_buf_cstr(buf, ". To take it down after all, call withdraw.");
    posting_lines_put_row_end(buf);
}

void posting_answer_lines_put_pub_prefix(posting_view_buf *buf, const posting_answer_lines_pub_row *row) {
    posting_view_buf_cstr(buf, "pub ");
    posting_view_buf_hex(buf, row->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, row->revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, row->channel);
    posting_view_buf_cstr(buf, " state=");
}

void posting_answer_lines_put_more_pubs(posting_view_buf *buf, size_t total, size_t shown) {
    if (total <= shown) return;
    posting_view_buf_cstr(buf, "more_publications=");
    posting_view_buf_u64(buf, total - shown);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_put_service_gone(posting_view_buf *buf, const posting_content_state *content,
                                           int64_t found_utc) {
    posting_view_buf_cstr(buf, "gone, the service no longer has the post, found ");
    approval_words_moment(buf, content, found_utc);
}

void posting_answer_lines_put_gone(posting_view_buf *buf, core_str_t number, bool is_typed) {
    if (!is_typed) {
        posting_view_buf_cstr(buf, "gone, the message is no longer on the channel");
        return;
    }
    posting_view_buf_cstr(buf, "live, but a look did not find message ");
    posting_view_buf_plain(buf, number.ptr, number.len);
    posting_view_buf_cstr(buf, ", a number typed by hand: look on the channel whether this post is online, and call withdraw only if it is not");
}

void posting_answer_lines_put_left_typed(posting_view_buf *buf, core_str_t number, bool not_found) {
    posting_view_buf_cstr(buf, ", as far as Simple knows the message is still on the channel");
    if (not_found) {
        posting_view_buf_cstr(buf, ", but a look did not find message ");
        posting_view_buf_plain(buf, number.ptr, number.len);
    }
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, "delete it there by hand and call resolve as `alerts` says");
}

void posting_answer_lines_put_what_differs(posting_view_buf *buf, const posting_content_state *content,
                                           const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    sent_words_event event;
    sent_words_read(content, pub_id, &event);
    if (event.sent.utc <= 0) posting_view_buf_cstr(buf, "; whether it names the right start and title is not known");
    else if (sent_words_differ(&event)) sent_words_put_old(buf, &event);
    else posting_view_buf_cstr(buf, "; its start and title are right, its text is the old one");
}
