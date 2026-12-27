#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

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

bool posting_facts_waits_for_its_day(const posting_view_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || facts->schedule == NULL) return false;
    return schedule_due_utc(facts->schedule, entry->post_id, &due_utc) && posting_facts_day_turned_quiet(facts, entry->post_id);
}

lost_words_step posting_facts_quiet_step(void) {
    return (lost_words_step){.action = "withdraw", .todo = "withdraw it, or schedule it for a day that is not quiet"};
}

void posting_facts_put_quiet_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step step = posting_facts_quiet_step();
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=",
                               "its day became a quiet day after its time was set, so it does not go out on that day");
    posting_answer_lines_put_step(buf, &step, entry->post_id);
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
