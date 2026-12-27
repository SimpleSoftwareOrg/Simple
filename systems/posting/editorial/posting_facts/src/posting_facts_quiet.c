#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/stands_now/stands_now.h"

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
    posting_facts_stands(buf, facts, entry, true);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_lines_put_row_end(buf);
}

void posting_facts_change_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 const char *prefix) {
    const publications_record *own = posting_facts_own_pub(facts, entry);
    const goes_out_facts goes = {.content = facts->content, .held = {.alerts = facts->alerts,
        .channels = facts->pubs->channels, .now_utc = facts->now_utc}};
    const goes_out_plan plan = {.post_id = entry->post_id, .channel = entry->channel};
    const stands_now_format format = {.prefix = prefix, .end = "", .is_change = true};
    if (own != NULL && own->state != EDITORIAL_PUB_DUE_STATE) return;
    if (stands_now_write_with(buf, &goes, &plan, &format) == STANDS_NOW_NO_ROOM) buf->overflow = true;
}

void posting_facts_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, bool where) {
    size_t mark;
    if (buf == NULL || facts == NULL || entry == NULL || facts->pubs == NULL) return;
    const goes_out_facts goes = {.content = facts->content, .held = {.alerts = facts->alerts,
        .channels = facts->pubs->channels, .now_utc = facts->now_utc}};
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = entry->due_utc,
        .channel = entry->channel, .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u};
    if (posting_facts_own_pub(facts, entry) == NULL) {
        if (stands_now_put(buf, &goes, &plan, where) == STANDS_NOW_NO_ROOM) buf->overflow = true;
        return;
    }
    mark = buf->used;
    posting_facts_change_stands(buf, facts, entry, where ? " as_things_stand=" : "as things stand: ");
    if (!where && buf->used != mark) posting_lines_put_row_end(buf);
}
