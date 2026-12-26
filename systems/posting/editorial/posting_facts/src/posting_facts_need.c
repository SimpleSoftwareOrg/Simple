#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static uint8_t posting_facts_after_live_of(const posting_view_facts *facts, const posts_entry *entry,
                                             const uint8_t **out_gone) {
    const posting_alert_record *after;
    if (facts->alerts == NULL || entry == NULL) return NEED_WORDS_MESSAGE_FINE;
    after = posting_alerts_after_live(facts->alerts, entry->post_id);
    if (after == NULL) return NEED_WORDS_MESSAGE_FINE;
    if (out_gone != NULL && after->kind == POSTING_ALERT_POST_GONE) *out_gone = after->subject;
    if (after->kind == POSTING_ALERT_POST_GONE && posting_facts_typed_number(facts, after->subject).len > 0u) return NEED_WORDS_MESSAGE_FINE;
    return after->kind == POSTING_ALERT_POST_GONE ? NEED_WORDS_MESSAGE_GONE : NEED_WORDS_MESSAGE_REJECTED;
}

static uint8_t message_of(const posting_view_facts *facts, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE ? posting_facts_after_live_of(facts, entry, NULL) : NEED_WORDS_MESSAGE_FINE;
}

static bool lacks_text(const posting_view_facts *facts, const posts_entry *entry) {
    core_str_t text = posts_text_of(facts->posts, entry->post_id);
    return !posting_utf8_says_something(text.ptr, text.len) && !posting_content_goes_bare(facts->content, entry->post_id);
}

static need_words_post look_at(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_channel channel;
    posting_picture_form_text refused;
    need_words_post post = {.state = entry->state, .pictures = entry->image_count, .message = message_of(facts, entry),
                            .has_begun = posting_rows_ahead(facts, entry) ? 0u : 1u};
    if (entry->state == EDITORIAL_POST_DRAFT) post.no_text = lacks_text(facts, entry) ? 1u : 0u;
    if (posting_answer_lines_changes_a_live_post(facts->content, entry)) return post;
    if (posting_content_channel_of(facts->content, entry->channel, &channel) && channel.has_desc != 0) {
        post.pictures_least = channel.desc.image_min;
    }
    if (post.pictures < post.pictures_least && posting_lines_event(facts->content, entry->event_id) == NULL) post.no_event = 1u;
    if (entry->state != EDITORIAL_POST_DRAFT) return post;
    refused = posting_picture_form_words(approval_words_picture_form(facts->content, entry->post_id));
    post.picture_refused = refused.start;
    post.picture_format = refused.rest;
    return post;
}

static uint8_t need_of(const posting_view_facts *facts, const posts_entry *entry, need_words_post *post) {
    uint8_t need;
    *post = look_at(facts, entry);
    need = need_words_of(post);
    if (need_words_lacks_part(need) && posting_facts_first(facts, entry).action != NULL) return NEED_WORDS_NOTHING;
    return need;
}

bool posting_view_lacks_picture(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post;
    return need_words_lacks_picture(need_of(facts, entry, &post));
}

bool posting_view_lacks_part(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post;
    return need_words_lacks_part(need_of(facts, entry, &post));
}

lost_words_step posting_facts_text_next(const posting_view_facts *facts, const posts_entry *entry) {
    lost_words_step step = lost_words_next(facts->content, entry->post_id, entry->state);
    bool refused = facts->order != NULL && facts->order->post_refused[entry - facts->posts->entries] != 0u;
    return posting_answer_lines_deny_draft(step, entry->state, refused, posting_facts_after_live_of(facts, entry, NULL));
}

lost_words_step posting_facts_next(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    lost_words_step step = posting_facts_first(facts, entry);
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL) return step;
    if (!need_words_lacks_part(need)) return posting_facts_text_next(facts, entry);
    step.action = need_words_action(need);
    step.todo = need_words_do(need);
    return step;
}

void posting_facts_put_need_wait(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 bool is_picture) {
    static const posting_view_labels wait_labels = {.why = " reason=", .step = " do="};
    static const posting_view_labels picture_labels = {.why = " do=", .step = "; "};
    posting_view_put_need(buf, facts, entry, is_picture ? &picture_labels : &wait_labels);
    if (!is_picture) posting_answer_lines_deny_do(buf, posting_facts_next(facts, entry));
}

static void posting_facts_fill_older(const posting_view_facts *facts, const posts_entry *entry,
                                     posting_answer_lines_need_out *need_out) {
    const pub_marks_books books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const uint8_t *pub_id;
    const publications_record *pub;
    if (entry->state != EDITORIAL_POST_DRAFT || posting_facts_first(facts, entry).action != NULL) return;
    need_out->older_message = posting_facts_after_live_of(facts, entry, &need_out->gone_pub_id);
    need_out->service_closed = pub_marks_pub_service_has_no(&books, need_out->gone_pub_id, entry->channel) ? 1u : 0u;
    if (facts->pubs == NULL || facts->follow == NULL) return;
    pub_id = posting_facts_lost_change(facts, entry->post_id);
    pub = pub_id == NULL ? NULL : publications_by_id(facts->pubs, pub_id);
    if (pub != NULL && pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE) need_out->lost_pub_id = pub_id;
}

void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    posting_answer_lines_need_out need_out = {
        .post = &post,
        .why_label = labels->why,
        .step_label = labels->step,
        .end = labels->end,
        .why_part = posting_answer_lines_label_part(labels->why),
        .step_part = posting_answer_lines_label_part(labels->step),
        .need = need,
        .is_show = labels->is_show ? 1u : 0u,
    };
    posting_facts_fill_older(facts, entry, &need_out);
    if (posting_answer_lines_put_need_or_older(buf, &need_out)) {
        posting_view_buf_mark_step(buf, need_words_action(need));
    }
}
