#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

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

static bool quiet_approval_holds(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    lost_words_rule rule;
    if (facts->content != NULL && posting_content_approval_of(facts->content, entry->post_id, &found)) {
        if (found.send_why != POSTING_APPROVAL_OK || found.pictures_why != POSTING_APPROVAL_OK) return false;
    }
    return !posting_facts_rule_check(facts, entry, &rule);
}

static bool waits_for_a_time(const posting_view_facts *facts, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_APPROVED_STATE && posting_facts_own_pub(facts, entry) == NULL &&
           !posting_facts_is_online(facts, entry->post_id);
}

bool posting_facts_waits_for_its_day(const posting_view_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    if (!quiet_approval_holds(facts, entry)) return false;
    if (waits_for_a_time(facts, entry)) return posting_facts_all_days_quiet(facts, entry);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || facts->schedule == NULL) return false;
    return schedule_due_utc(facts->schedule, entry->post_id, &due_utc) && posting_facts_day_turned_quiet(facts, entry->post_id);
}

static int64_t quiet_start_utc(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    if (event != NULL && event->has_core != 0) return event->start_utc;
    return entry->event_start_utc;
}

static bool quiet_all_weekdays(const rules_state *rules, uint8_t channel) {
    const rules_cadence_set *rhythm = rules_channel_of(rules, channel);
    return rhythm != NULL && (rhythm->quiet_weekdays & 0x7Fu) == 0x7Fu;
}

static bool quiet_span_is_all_quiet(const rules_state *rules, uint8_t channel, int32_t first_day, int32_t last_day) {
    const int64_t span = (int64_t)last_day - (int64_t)first_day;
    if (span < 0) return false;
    if (span >= (int64_t)(RULES_QUIET_DATES_MAX + 7)) return quiet_all_weekdays(rules, channel);
    for (int32_t day = first_day; day <= last_day; day++) {
        if (schedule_choice_day_refusal(rules, channel, day) != POSTING_WHEN_QUIET_DAY) return false;
    }
    return true;
}

bool posting_facts_all_days_quiet(const posting_view_facts *facts, const posts_entry *entry) {
    int64_t start_utc;
    if (facts == NULL || entry == NULL || facts->rules == NULL || facts->rules->zone_set == 0u) return false;
    if (posting_phase_never_starts(entry->event_id)) return quiet_all_weekdays(facts->rules, entry->channel);
    start_utc = quiet_start_utc(facts, entry);
    if (start_utc <= facts->now_utc) return false;
    return quiet_span_is_all_quiet(facts->rules, entry->channel,
                                   rules_local_day(&facts->rules->zone, facts->now_utc),
                                   rules_local_day(&facts->rules->zone, start_utc));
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

static stands_now_outcome put_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place) {
    const publications_record *own = posting_facts_own_pub(facts, entry);
    const posting_out_own left = posting_out_text_of(facts->content, entry->post_id).own;
    const goes_out_facts goes = {.content = facts->content, .held = {.alerts = facts->alerts,
        .channels = facts->pubs->channels, .now_utc = facts->now_utc}, .rules = facts->rules, .refuses = rules_refuse_text};
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = entry->due_utc,
        .channel = entry->channel, .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u};
    if (goes_out_is_handed_over(&goes, &plan)) return stands_now_put(buf, &goes, &plan, place == STANDS_NOW_WHERE);
    if ((own != NULL && own->state != EDITORIAL_PUB_DUE_STATE) || left == POSTING_OUT_OWN_WENT || left == POSTING_OUT_OWN_UNSENT) return STANDS_NOW_NONE;
    if (posting_facts_next_change(facts, entry->post_id, entry->channel).is_for_a_person != 0) return STANDS_NOW_NONE;
    if (own != NULL || place == STANDS_NOW_APPROVED) return stands_now_put_change(buf, &goes, &plan, place);
    return stands_now_put(buf, &goes, &plan, place == STANDS_NOW_WHERE);
}

void posting_facts_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place) {
    if (buf == NULL || facts == NULL || entry == NULL || facts->pubs == NULL) return;
    if (put_stands(buf, facts, entry, place) == STANDS_NOW_NO_ROOM) buf->overflow = true;
}
