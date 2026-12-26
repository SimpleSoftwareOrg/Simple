#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static uint8_t message_of(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *after;
    if (facts->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NEED_WORDS_MESSAGE_FINE;
    after = posting_alerts_after_live(facts->alerts, entry->post_id);
    if (after == NULL) return NEED_WORDS_MESSAGE_FINE;
    if (after->kind == POSTING_ALERT_POST_GONE && posting_facts_typed_number(facts, after->subject).len > 0u) return NEED_WORDS_MESSAGE_FINE;
    return after->kind == POSTING_ALERT_POST_GONE ? NEED_WORDS_MESSAGE_GONE : NEED_WORDS_MESSAGE_REJECTED;
}

static bool lacks_text(const posting_view_facts *facts, const posts_entry *entry) {
    core_str_t text = posts_text_of(facts->posts, entry->post_id);
    return !posting_utf8_says_something(text.ptr, text.len) && !posting_content_goes_bare(facts->content, entry->post_id);
}

static bool changes_a_live_post(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    return posting_content_approval_of(facts->content, entry->post_id, &found) && found.edits_live != 0;
}

static need_words_post look_at(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_channel channel;
    posting_picture_form_text refused;
    need_words_post post = {.state = entry->state, .pictures = entry->image_count, .message = message_of(facts, entry),
                            .has_begun = posting_rows_ahead(facts, entry) ? 0u : 1u};
    if (entry->state == EDITORIAL_POST_DRAFT) post.no_text = lacks_text(facts, entry) ? 1u : 0u;
    if (changes_a_live_post(facts, entry)) return post;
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

lost_words_step posting_facts_next(const posting_view_facts *facts, const posts_entry *entry) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    lost_words_step step = posting_facts_first(facts, entry);
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL) return step;
    if (!need_words_lacks_part(need)) return lost_words_next(facts->content, entry->post_id, entry->state);
    step.action = need_words_action(need);
    step.todo = need_words_do(need);
    return step;
}

static void posting_facts_need_with(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                    bool is_wait) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    posting_answer_lines_need_out out = {
        .post = &post,
        .why_label = is_wait ? " reason=" : " do=",
        .step_label = is_wait ? " do=" : "; ",
        .why_part = is_wait ? POSTING_PART_REASON : POSTING_PART_DO,
        .step_part = is_wait ? POSTING_PART_DO : POSTING_PART_NONE,
        .need = need,
    };
    if (!need_words_lacks_part(need) && !need_words_is_after_live(need)) return;
    posting_answer_lines_put_need_text(buf, &out);
    if (out.why_part == POSTING_PART_DO || out.step_part == POSTING_PART_DO) posting_view_buf_mark_step(buf, need_words_action(need));
}

void posting_facts_put_need_wait(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 bool is_picture) {
    posting_facts_need_with(buf, facts, entry, !is_picture);
}

void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    posting_answer_lines_need_out out = {
        .post = &post,
        .why_label = labels->why,
        .step_label = labels->step,
        .end = labels->end,
        .why_part = posting_answer_lines_label_part(labels->why),
        .step_part = posting_answer_lines_label_part(labels->step),
        .need = need,
    };
    if (!need_words_lacks_part(need) && !need_words_is_after_live(need)) return;
    if (labels->is_show && need == NEED_WORDS_PICTURE_REFUSED) return;
    posting_answer_lines_put_need_text(buf, &out);
    if (out.why_part == POSTING_PART_DO || out.step_part == POSTING_PART_DO) posting_view_buf_mark_step(buf, need_words_action(need));
}
