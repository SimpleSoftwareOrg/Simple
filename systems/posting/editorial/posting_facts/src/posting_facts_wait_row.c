#include <string.h>

#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_told[entry - facts->posts->entries] == POSTING_ALERT_POST_MISSED;
}

bool posting_view_is_lost_plan(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_told[entry - facts->posts->entries] == POSTING_ALERT_APPROVAL_LOST;
}

int64_t posting_view_wait_stamp(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT ? entry->created_us : entry->updated_us;
}

void posting_view_put_proposed(posting_view_buf *buf, const posting_when_plan *plan) {
    if (plan->kind == POSTING_WHEN_PLAN_NONE) return;
    posting_view_buf_cstr(buf, " proposed=");
    posting_when_put_row(buf, plan);
}

bool posting_view_is_kept(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE || entry->origin != EDITORIAL_ORIGIN_PERSON) return false;
    if (entry->reason != EDITORIAL_STALE_EVENT_CHANGED && entry->reason != EDITORIAL_STALE_RULE_CHANGED) return false;
    return drafting_event_find(facts->drafting, entry->event_id) != NULL;
}

static void format_wait_head(posting_view_buf *buf, uint32_t revision, uint8_t channel, const char *state) {
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " state=");
    posting_view_buf_cstr(buf, state);
}

static void format_wait_ids(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_id(buf, "pub ", pub_id);
    posting_view_buf_id(buf, " post=", post_id);
}

static void format_wait_missed(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    if (missed == NULL) return;
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "");
    posting_view_append_missed(buf, facts, missed);
    posting_view_put_alert_action(buf, facts, missed);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

lost_words_step posting_facts_wait_step(const posting_view_facts *facts, const posts_entry *entry) {
    lost_words_step step = posting_facts_next(facts, entry);
    if (strcmp(step.action, "edit") == 0 && posting_view_is_kept(facts, entry)) step.action = "show";
    return step;
}

static bool put_what_it_waits_for(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step kept = posting_facts_kept_step(facts, entry);
    if (kept.action == NULL) return false;
    posting_facts_put_todo(buf, &kept);
    return true;
}

static void format_wait_quiet(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_facts_put_quiet_row(buf, facts, entry);
}

static void format_wait_nowhere(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_facts_put_nowhere_row(buf, facts, entry);
}

static void put_wait_step(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const posting_when_plan *proposed) {
    static const posting_view_labels labels = {" reason=", " do=", "", false};
    const lost_words_step step = posting_facts_wait_step(facts, entry);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, step.action);
    if (step.pub_id != NULL) posting_view_buf_id(buf, " pub_id=", step.pub_id);
    if (!put_what_it_waits_for(buf, facts, entry)) posting_view_put_need(buf, facts, entry, &labels);
    posting_view_put_proposed(buf, proposed);
}

static void format_wait_post(const posting_view_facts *facts, const posts_entry *entry, const posting_when_plan *proposed,
                             posting_view_buf *buf) {
    static const char TOO_LATE[] = " reason=not sent: the event has begun action=none do=nothing, this row ends with the event";
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_view_buf_cstr(buf, " ts=");
    posting_view_buf_i64(buf, posting_view_wait_stamp(entry) / 1000000);
    if (posting_rows_too_late(facts, entry)) posting_view_buf_cstr(buf, TOO_LATE);
    else put_wait_step(buf, facts, entry, proposed);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub_reason(posting_view_buf *buf, const publications_book *pubs,
                                   const publications_record *rec) {
    core_str_t note;
    if (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE || rec->reason != EDITORIAL_WAIT_DESK_CONTENT) return;
    note = publications_text(pubs, rec);
    posting_view_buf_cstr(buf, " reason=desk_content");
    if (note.len > 0u && note.ptr != NULL) {
        posting_view_buf_cstr(buf, " (");
        posting_view_buf_plain(buf, note.ptr, note.len);
        posting_view_buf_raw(buf, ")", 1u);
    }
}

static uint32_t limit_of(const posting_view_facts *facts) {
    return posting_missed_limit(facts->alerts == NULL ? 0u : facts->alerts->missed_limit_s);
}

static bool has_begun(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *post = rec->due_utc == 0 ? NULL : posts_find(facts->posts, rec->post_id);
    if (post == NULL) return false;
    return posting_missed_past_start(rec->due_utc, posting_phase_start_of(post->event_id, post->event_start_utc), facts->now_utc);
}

static void put_withdraw(posting_view_buf *buf, const publications_record *rec) {
    posting_view_buf_id(buf, " action=withdraw post_id=", rec->post_id);
    posting_view_buf_cstr(buf, " do=");
}

static const char *late_words(change_held_why why) {
    if (why == CHANGE_HELD_QUEUED) return " late, but it still goes out when the bot takes calls again: to stop it, withdraw it";
    if (why == CHANGE_HELD_PAUSED) return " late, so it does not go out any more: withdraw it, or schedule it for a new time after the pause";
    return " late, so it does not go out any more: withdraw it, or let the channel run again and then schedule it for a new time";
}

static bool put_too_late(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec, change_held_why why) {
    if (has_begun(facts, rec)) {
        put_withdraw(buf, rec);
        posting_view_buf_cstr(buf, "the event has begun, so it does not go out any more: withdraw it");
        return true;
    }
    if (rec->due_utc == 0 || !posting_missed_is_late(rec->due_utc, facts->now_utc, limit_of(facts))) return false;
    put_withdraw(buf, rec);
    posting_view_buf_cstr(buf, "it is more than ");
    posting_view_buf_length(buf, limit_of(facts));
    posting_view_buf_cstr(buf, late_words(why));
    return true;
}

static void put_unless_late(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    if (rec->due_utc == 0) return;
    posting_view_buf_cstr(buf, ", if it is not more than ");
    posting_view_buf_length(buf, limit_of(facts));
    posting_view_buf_cstr(buf, " late by then");
}

static void put_after_pause(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    posting_view_buf_cstr(buf, " action=none do=nothing: Simple sends the ");
    posting_view_buf_cstr(buf, rec->due_utc == 0 ? "new text" : "post");
    posting_view_buf_cstr(buf, " by itself after the pause");
    put_unless_late(buf, facts, rec);
}

static void put_channel_step(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec, bool is_disabled) {
    posting_view_buf_cstr(buf, is_disabled ? " action=channel_set channel=" : " action=switch_set channel=");
    posting_view_buf_u64(buf, rec->channel);
    if (!is_disabled) return;
    posting_view_buf_cstr(buf, " do=enable the channel again: then it goes out by itself");
    put_unless_late(buf, facts, rec);
}

static void put_run_again(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    static const char QUEUED[] = " action=none do=nothing: Simple sends the post by itself after the pause, even if the channel is disabled or "
                                 "switched off by then; to stop it, withdraw it";
    static const char QUIET[] = " quiet_day=today became a quiet day, and this post is not held for it: withdraw it if it should not go out";
    const change_held_why why = posting_facts_held_send(facts, rec);
    if (put_too_late(buf, facts, rec, why)) return;
    if (why == CHANGE_HELD_QUEUED) posting_view_buf_cstr(buf, QUEUED);
    else if (why == CHANGE_HELD_PAUSED) put_after_pause(buf, facts, rec);
    else put_channel_step(buf, facts, rec, why == CHANGE_HELD_DISABLED);
    if (posting_facts_goes_out_on_a_quiet_day(facts, rec)) posting_view_buf_cstr(buf, QUIET);
}

static void format_wait_stopped(const posting_view_facts *facts, const publications_record *rec,
                                posting_view_buf *buf) {
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, "");
    if (posting_facts_held_deletion(facts, rec) != CHANGE_HELD_NOT) {
        posting_facts_put_leaving_wait(buf, facts, rec);
    } else if (posting_view_append_stopped(buf, facts, rec->pub_id)) {
        put_run_again(buf, facts, rec);
    }
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub(const posting_view_facts *facts, const publications_record *rec,
                            posting_view_buf *buf) {
    if (posting_view_held_group(facts, rec) != POSTING_VIEW_GROUP_NONE) {
        format_wait_stopped(facts, rec, buf);
        return;
    }
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, posting_view_pub_state_name(rec->state));
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_view_pub_action_name(rec->state, rec->reason));
    if (facts->order->pub_waits[rec - facts->pubs->records] == POSTING_VIEW_GROUP_PACKS) {
        posting_view_buf_cstr(buf, " do=");
        posting_view_buf_cstr(buf, need_words_pack(posting_rows_ahead(facts, posts_find(facts->posts, rec->post_id))));
    }
    format_wait_pub_reason(buf, facts->pubs, rec);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static const char *step_beside(const lost_words_step *step) {
    if (strcmp(step->action, "approve") == 0) return ": approve that one, or withdraw it";
    return ": do first what its own row says, or withdraw it";
}

static void put_missing(const posting_view_facts *facts, const posts_entry *held, uint32_t count, posting_view_buf *buf) {
    const posting_facts_missing missing = posting_facts_missing_beside(facts, held);
    lost_words_put_action(buf, &missing.step, missing.post_id);
    posting_view_buf_cstr(buf, " do=this post is approved already and waits for ");
    if (count > 1u) {
        posting_view_buf_u64(buf, count);
        posting_view_buf_cstr(buf, " other posts of the week, first for ");
    }
    posting_view_buf_id(buf, "post ", missing.post_id);
    posting_view_buf_cstr(buf, step_beside(&missing.step));
}

static void format_wait_held(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(facts, entry, &counts) ||
        !posting_view_facts_pub_id(entry, pub_id)) return;
    format_wait_ids(buf, pub_id, entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "held");
    put_missing(facts, entry, counts.blocking, buf);
    posting_view_buf_cstr(buf, " reason=");
    posting_when_put_held(buf, counts.approved, counts.total);
    posting_facts_put_nowhere_note(buf, facts, entry);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_order_key *item, const posting_when_plan *proposed,
                                posting_view_buf *buf) {
    if (item->kind == POSTING_VIEW_ROW_PUB) {
        format_wait_pub(facts, &facts->pubs->records[item->slot], buf);
    } else if (item->kind == POSTING_VIEW_ROW_HELD) {
        format_wait_held(facts, &facts->posts->entries[item->slot], buf);
    } else if (posting_view_is_missed_post(facts, &facts->posts->entries[item->slot])) {
        format_wait_missed(facts, &facts->posts->entries[item->slot], buf);
    } else if (facts->order->post_waits[item->slot] == POSTING_VIEW_GROUP_NOWHERE) {
        format_wait_nowhere(facts, &facts->posts->entries[item->slot], buf);
    } else if (facts->order->post_waits[item->slot] == POSTING_VIEW_GROUP_QUIET) {
        format_wait_quiet(facts, &facts->posts->entries[item->slot], buf);
    } else {
        format_wait_post(facts, &facts->posts->entries[item->slot], proposed, buf);
    }
}
