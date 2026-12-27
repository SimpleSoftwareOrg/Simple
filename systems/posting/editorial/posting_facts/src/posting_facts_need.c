#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static uint8_t need_of(const posting_view_facts *facts, const posts_entry *entry, need_words_post *post) {
    const post_known_books books = posting_facts_books(facts);
    uint8_t need;
    *post = post_known_look_at(&books, entry, facts->now_utc);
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
    const post_known_books books = posting_facts_books(facts);
    const publications_record *own = post_known_own_pub(&books, entry);
    if (own != NULL && own->state == EDITORIAL_PUB_LIVE_STATE) return false;
    if (posting_facts_goes_nowhere(facts, entry)) return false;
    if (step->action != NULL && (strcmp(step->action, "route_ids_set") == 0 || strcmp(step->action, "show") == 0)) return false;
    return post_known_is_too_long(&books, entry);
}

lost_words_step posting_facts_text_next(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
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
    return posting_answer_lines_guard_draft(step, entry->state, verdict, post_known_after_live_of(&books, entry, NULL));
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
    step.sends = need_words_sends(need);
    return step;
}

static bool today_is_quiet(const posting_view_facts *facts, const posts_entry *entry) {
    if (facts->rules == NULL || entry->channel == 0u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    return rules_quiet_at(facts->rules, entry->channel, rules_local_day(&facts->rules->zone, facts->now_utc)) != 0u;
}

static void put_another_day(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const lost_words_step *step) {
    static const lost_words_step again = {.action = "schedule", .names_a_day = 1u};
    static const char another[] = "schedule it for another day, today is a quiet day; or withdraw it";
    if (step->action == NULL || strcmp(step->action, "schedule") != 0 || !today_is_quiet(facts, entry)) return;
    if (posting_view_buf_part_of(buf, POSTING_PART_DO).len > 0u) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=",
                               posting_facts_all_days_quiet(facts, entry) ? posting_answer_lines_all_quiet_todo(&again) : another);
}

void posting_facts_put_need_wait(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 bool is_picture) {
    posting_view_put_need(buf, facts, entry, posting_answer_lines_need_labels(is_picture));
    if (is_picture) return;
    const lost_words_step step = posting_facts_next(facts, entry);
    posting_answer_lines_deny_do(buf, step);
    put_another_day(buf, facts, entry, &step);
}

static void posting_facts_fill_older(const posting_view_facts *facts, const posts_entry *entry,
                                     posting_answer_lines_need_out *need_out) {
    const post_known_books books = posting_facts_books(facts);
    const pub_marks_books mark_books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const uint8_t *pub_id;
    const publications_record *pub;
    if (entry->state != EDITORIAL_POST_DRAFT || posting_facts_first(facts, entry).action != NULL) return;
    need_out->older_message = post_known_after_live_of(&books, entry, &need_out->gone_pub_id);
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
