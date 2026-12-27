#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static uint8_t posting_facts_after_live_of(const posting_view_facts *facts, const posts_entry *entry,
                                             const uint8_t **out_gone) {
    const posting_alert_record *after = facts->alerts == NULL || entry == NULL ? NULL : posting_alerts_after_live(facts->alerts, entry->post_id);
    const bool has_typed = after != NULL && after->kind == POSTING_ALERT_POST_GONE && posting_facts_typed_number(facts, after->subject).len > 0u;
    return posting_answer_lines_after_live_state(after, has_typed, out_gone);
}

static uint8_t message_of(const posting_view_facts *facts, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE ? posting_facts_after_live_of(facts, entry, NULL) : NEED_WORDS_MESSAGE_FINE;
}

static bool is_too_long(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_channel *channel = facts == NULL || facts->pubs == NULL || entry == NULL ? NULL : publications_channel_of(facts->pubs, entry->channel);
    if (facts == NULL || entry == NULL || facts->posts == NULL) return false;
    return posting_answer_lines_text_too_long(facts->content, entry, posts_text_of(facts->posts, entry->post_id), channel == NULL ? 0u : channel->mode);
}

static need_words_post look_at(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *own = posting_facts_own_pub(facts, entry);
    need_words_post post = {.state = entry->state, .pictures = entry->image_count, .message = message_of(facts, entry),
                            .has_begun = posting_rows_ahead(facts, entry) ? 0u : 1u};
    if (entry->state == EDITORIAL_POST_DRAFT && (own == NULL || own->state != EDITORIAL_PUB_LIVE_STATE)) {
        post.too_long = is_too_long(facts, entry) ? 1u : 0u;
    }
    if (entry->state == EDITORIAL_POST_DRAFT) post.no_text = post_known_lacks_text(&books, entry) ? 1u : 0u;
    posting_answer_lines_fill_need_pictures(facts->content, entry, &post);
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

static bool needs_shorter_text(const posting_view_facts *facts, const posts_entry *entry,
                               const lost_words_step *step) {
    const publications_record *own = posting_facts_own_pub(facts, entry);
    if (own != NULL && own->state == EDITORIAL_PUB_LIVE_STATE) return false;
    if (posting_facts_goes_nowhere(facts, entry)) return false;
    if (step->action != NULL && (strcmp(step->action, "route_ids_set") == 0 || strcmp(step->action, "show") == 0)) return false;
    return is_too_long(facts, entry);
}

lost_words_step posting_facts_text_next(const posting_view_facts *facts, const posts_entry *entry) {
    lost_words_step step = lost_words_next(facts->content, entry->post_id, entry->state);
    uint8_t verdict = POSTING_APPROVE_NOT_ASKED;
    if (needs_shorter_text(facts, entry, &step)) {
        uint8_t state = posting_facts_is_online(facts, entry->post_id) ? EDITORIAL_POST_STALE_STATE : entry->state;
        return posting_answer_lines_too_long_step(state);
    }
    step = posting_answer_lines_plan_step(facts->content, entry,
                                          facts->approve_ask == NULL ? NULL : &facts->approve_ask->room.approval, step);
    if (step.action != NULL && strcmp(step.action, "approve") == 0) {
        verdict = posting_facts_may_approve(facts, entry);
    }
    return posting_answer_lines_guard_draft(step, entry->state, verdict, posting_facts_after_live_of(facts, entry, NULL));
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
    posting_view_put_need(buf, facts, entry, posting_answer_lines_need_labels(is_picture));
    if (!is_picture) posting_answer_lines_deny_do(buf, posting_facts_next(facts, entry));
}

static void posting_facts_fill_older(const posting_view_facts *facts, const posts_entry *entry,
                                     posting_answer_lines_need_out *need_out) {
    const post_known_books books = posting_facts_books(facts);
    const pub_marks_books mark_books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const uint8_t *pub_id;
    const publications_record *pub;
    if (entry->state != EDITORIAL_POST_DRAFT || posting_facts_first(facts, entry).action != NULL) return;
    need_out->older_message = posting_facts_after_live_of(facts, entry, &need_out->gone_pub_id);
    need_out->service_closed = pub_marks_pub_service_has_no(&mark_books, need_out->gone_pub_id, entry->channel) ? 1u : 0u;
    if (facts->pubs == NULL || facts->follow == NULL) return;
    pub_id = post_known_lost_change(&books, entry->post_id);
    pub = pub_id == NULL ? NULL : publications_by_id(facts->pubs, pub_id);
    if (pub != NULL && pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE) need_out->lost_pub_id = pub_id;
}

void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels) {
    need_words_post post;
    uint8_t need = need_of(facts, entry, &post);
    posting_answer_lines_need_out need_out = posting_answer_lines_need_out_of(&post, labels, need);
    posting_facts_fill_older(facts, entry, &need_out);
    if (posting_answer_lines_put_need_or_older(buf, &need_out)) {
        posting_view_buf_mark_step(buf, need_words_action(need));
    }
}
