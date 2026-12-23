#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

static uint8_t message_of(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *after;
    if (facts->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NEED_WORDS_MESSAGE_FINE;
    after = posting_alerts_after_live(facts->alerts, entry->post_id);
    if (after == NULL) return NEED_WORDS_MESSAGE_FINE;
    return after->kind == POSTING_ALERT_POST_GONE ? NEED_WORDS_MESSAGE_GONE : NEED_WORDS_MESSAGE_REJECTED;
}

static need_words_post need_of(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_channel channel;
    need_words_post post = {.state = entry->state, .pictures = entry->image_count, .message = message_of(facts, entry)};
    if (posting_content_channel_of(facts->content, entry->channel, &channel) && channel.has_desc != 0) {
        post.pictures_least = channel.desc.image_min;
    }
    if (post.pictures < post.pictures_least && posting_lines_event(facts->content, entry->event_id) == NULL) post.no_event = 1u;
    if (entry->state == EDITORIAL_POST_DRAFT) post.picture_refused = approval_words_picture_refused(facts->content, entry->post_id);
    return post;
}

bool posting_view_lacks_picture(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post = need_of(facts, entry);
    return need_words_lacks_picture(need_words_of(&post));
}

const char *posting_view_step(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post = need_of(facts, entry);
    uint8_t need = need_words_of(&post);
    if (need_words_lacks_picture(need)) return need_words_action(need);
    return lost_words_next(facts->content, entry->post_id, entry->state).action;
}

void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels) {
    need_words_post post = need_of(facts, entry);
    uint8_t need = need_words_of(&post);
    if (!need_words_lacks_picture(need) && need != NEED_WORDS_GONE && need != NEED_WORDS_REJECTED) return;
    if (labels->is_show && need == NEED_WORDS_PICTURE_REFUSED) return;
    posting_view_buf_cstr(buf, labels->why);
    need_words_put_why(buf, &post);
    posting_view_buf_cstr(buf, labels->step);
    posting_view_buf_cstr(buf, need_words_do(need));
    posting_view_buf_cstr(buf, labels->end);
}
