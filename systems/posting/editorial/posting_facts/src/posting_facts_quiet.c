#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/editorial/stopped_words/stopped_words.h"

bool posting_facts_day_turned_quiet(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const schedule_entry *plan = facts->schedule == NULL ? NULL : schedule_find(facts->schedule, post_id);
    if (plan == NULL) return false;
    if (schedule_day_turned_quiet(facts->schedule, facts->rules, plan, plan->due_utc)) return true;
    return plan->due_utc <= facts->now_utc && schedule_day_turned_quiet(facts->schedule, facts->rules, plan, facts->now_utc);
}

bool posting_facts_goes_out_on_a_quiet_day(const posting_view_facts *facts, const publications_record *rec) {
    const int32_t today = rules_local_day(&facts->rules->zone, facts->now_utc);
    if (facts->schedule == NULL || rec->due_utc == 0) return false;
    return rules_quiet_at(facts->rules, rec->channel, today) > schedule_planned_at(facts->schedule, rec->post_id);
}

static bool waits_for_a_time(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    return entry->state == EDITORIAL_POST_APPROVED_STATE && post_known_own_pub(&books, entry) == NULL &&
           !posting_facts_is_online(facts, entry->post_id);
}

bool posting_facts_waits_for_its_day(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    int64_t due_utc = 0;
    if (!post_known_quiet_holds(&books, entry)) return false;
    if (waits_for_a_time(facts, entry)) return posting_facts_all_days_quiet(facts, entry);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || facts->schedule == NULL) return false;
    return schedule_due_utc(facts->schedule, entry->post_id, &due_utc) && posting_facts_day_turned_quiet(facts, entry->post_id);
}

bool posting_facts_all_days_quiet(const posting_view_facts *facts, const posts_entry *entry) {
    if (facts == NULL || entry == NULL) return false;
    return schedule_choice_all_days_quiet(facts->rules, facts->content, entry, facts->now_utc);
}

lost_words_step posting_facts_quiet_step(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_facts_all_days_quiet(facts, entry) ? posting_answer_lines_quiet_all_step() : posting_answer_lines_quiet_step();
}

void posting_facts_put_quiet_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step step = posting_facts_quiet_step(facts, entry);
    posting_answer_lines_put_quiet_row(buf, entry->state, entry->post_id, &step);
    posting_facts_stands(buf, facts, entry, STANDS_NOW_WHERE);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_lines_put_row_end(buf);
}

bool posting_facts_breaks_a_rule(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    lost_words_rule rule;
    return entry != NULL && posting_facts_rule_check(facts, entry, &rule);
}

static goes_out_why why_when_open(const posting_view_facts *facts, const publications_record *rec) {
    const goes_out_facts goes = {.content = facts->content, .held = {.alerts = facts->alerts,
        .channels = facts->pubs->channels, .now_utc = facts->now_utc}, .rules = facts->rules, .refuses = rules_refuse_text};
    const goes_out_plan plan = {.post_id = rec->post_id, .due_utc = rec->due_utc, .channel = rec->channel};
    return facts->content == NULL ? GOES_OUT_BY_ITSELF : goes_out_when_open(&goes, &plan);
}

uint8_t posting_facts_goes_no_more(const posting_view_facts *facts, const publications_record *rec) {
    const goes_out_why why = why_when_open(facts, rec);
    return why == GOES_OUT_HANDED_OVER ? STOPPED_WORDS_HANDED_OVER : why == GOES_OUT_NO_YES ? STOPPED_WORDS_NO_YES : 0u;
}

bool posting_facts_corrects_by_hand(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->due_utc != 0 || facts->content == NULL || posting_facts_breaks_a_rule(facts, rec)) return false;
    if (posting_facts_next_change(facts, rec->post_id, rec->channel).is_for_a_person != 0) return true;
    return why_when_open(facts, rec) == GOES_OUT_OLD_ONLINE;
}

static goes_out_plan stand_plan_of(const posting_view_facts *facts, const posts_entry *entry) {
    return (goes_out_plan){.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel,
                           .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u,
                           .all_quiet = posting_facts_all_days_quiet(facts, entry) ? 1u : 0u};
}

static stands_now_outcome put_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *own = post_known_own_pub(&books, entry);
    const posting_out_own left = posting_out_text_of(facts->content, entry->post_id).own;
    const goes_out_facts goes = {.content = facts->content, .held = {.alerts = facts->alerts,
        .channels = facts->pubs->channels, .now_utc = facts->now_utc}, .rules = facts->rules, .refuses = rules_refuse_text};
    const goes_out_plan plan = stand_plan_of(facts, entry);
    if (goes_out_is_handed_over(&goes, &plan)) return stands_now_put(buf, &goes, &plan, place == STANDS_NOW_WHERE);
    if ((own != NULL && own->state != EDITORIAL_PUB_DUE_STATE) || left == POSTING_OUT_OWN_WENT || left == POSTING_OUT_OWN_UNSENT) return STANDS_NOW_NONE;
    if (posting_facts_next_change(facts, entry->post_id, entry->channel).is_for_a_person != 0) return STANDS_NOW_NONE;
    if (own != NULL || place == STANDS_NOW_APPROVED) return stands_now_put_change(buf, &goes, &plan, place);
    return stands_now_put(buf, &goes, &plan, place == STANDS_NOW_WHERE);
}

void posting_facts_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place) {
    if (buf == NULL || facts == NULL || entry == NULL || facts->pubs == NULL) return;
    if (place == STANDS_NOW_APPROVED && stands_now_put_older_pack(buf, facts->content, entry->post_id)) return;
    if (put_stands(buf, facts, entry, place) == STANDS_NOW_NO_ROOM) buf->overflow = true;
}
