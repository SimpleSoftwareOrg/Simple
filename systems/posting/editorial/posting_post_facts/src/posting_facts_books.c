#include <string.h>

#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"

static bool posting_facts_name_has_term(const posting_view_facts *facts, const posts_entry *entry,
                                        const rules_text_answer *found) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    uint8_t name_bytes[sizeof event->name];
    if (event == NULL || event->has_name == 0u || event->name_len > sizeof name_bytes) return false;
    memcpy(name_bytes, event->name, event->name_len);
    return rules_found_in_text(facts->rules, name_bytes, event->name_len, found);
}

static bool posting_facts_fill_rule(const posting_view_facts *facts, const posts_entry *entry,
                                    const rules_text_answer *ans, lost_words_rule *rule) {
    const core_str_t text = posts_text_of(facts->posts, entry->post_id);
    if (ans->allowed != 0u || (ans->reason != RULES_REFUSE_RESTRICTED_TERM && ans->reason != RULES_REFUSE_PRICE)) return false;
    *rule = (lost_words_rule){.text = text.ptr, .text_len = text.len, .match_offset = ans->match_offset,
                              .match_len = ans->match_len, .reason = rules_posting_reason(ans->reason),
                              .in_event_name = posting_facts_name_has_term(facts, entry, ans) ? 1u : 0u};
    return true;
}

bool posting_facts_rule_check(const void *context, const posts_entry *entry, lost_words_rule *rule) {
    const posting_view_facts *facts = context;
    core_str_t text;
    rules_post_text_req req;
    rules_text_answer ans;
    if (facts == NULL || facts->rules == NULL || facts->posts == NULL || entry == NULL) return false;
    text = posts_text_of(facts->posts, entry->post_id);
    if (text.ptr == NULL || text.len == 0u) return false;
    req = (rules_post_text_req){.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = entry->channel};
    rules_check_post_text(facts->rules, &req, &ans);
    return posting_facts_fill_rule(facts, entry, &ans, rule);
}

bool posting_facts_fill_rule_state(const posting_view_facts *facts, const posts_entry *entry, lost_words_rule *rule) {
    posting_content_approval found;
    if (entry == NULL || entry->state != EDITORIAL_POST_STALE_STATE || entry->reason != EDITORIAL_STALE_RULE_CHANGED) {
        return false;
    }
    if (!posting_facts_rule_check(facts, entry, rule)) return false;
    rule->is_online = facts->content != NULL && posting_content_approval_of(facts->content, entry->post_id, &found) &&
                      posting_content_stays_online(&found) ? 1u : 0u;
    rule->all_quiet = posting_facts_all_days_quiet(facts, entry) ? 1u : 0u;
    return true;
}

post_known_books posting_facts_books(const posting_view_facts *facts) {
    if (facts == NULL) return (post_known_books){0};
    return (post_known_books){.content = facts->content, .posts = facts->posts, .pubs = facts->pubs,
                              .follow = facts->follow, .alerts = facts->alerts, .drafting = facts->drafting,
                              .rule_check = posting_facts_rule_check, .rule_context = facts};
}

core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_typed_number(&books, pub_id);
}

pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const uint8_t *post_id, uint8_t channel) {
    const pub_follow_facts asked = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content};
    if (facts->follow == NULL || facts->pubs == NULL) return (pub_follow_next){0};
    return pub_follow_next_change(&asked, post_id, channel);
}

const publications_record *posting_facts_own_pub(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (facts->pubs == NULL || !publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return NULL;
    return publications_by_id(facts->pubs, pub_id);
}

bool posting_facts_leaves_again(const posting_view_facts *facts, const posts_entry *entry) {
    const schedule_entry *plan;
    if (facts == NULL || entry == NULL || facts->schedule == NULL) return false;
    plan = schedule_find(facts->schedule, entry->post_id);
    if (plan == NULL || plan->revision != entry->revision) return false;
    return plan->fired == SCHEDULE_FIRED_AGAIN && plan->missed == 0u;
}

void posting_facts_put_name_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_names_append_tail(buf, facts, entry, " channel_name=");
    posting_lines_put_row_end(buf);
}
