#include <string.h>

#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/stopped_words/stopped_words.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_told[entry - facts->posts->entries] == POSTING_ALERT_POST_MISSED;
}

bool posting_view_is_lost_plan(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_told[entry - facts->posts->entries] == POSTING_ALERT_APPROVAL_LOST;
}

void posting_facts_put_wait_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    posting_names_append_tail(buf, facts, entry, " channel=");
    post_known_put_side(&books, buf, entry);
    posting_lines_put_row_end(buf);
}

static void format_wait_missed(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    const posting_alert_record *missed = post_known_missed_of(&books, entry);
    const posting_answer_lines_wait_head head = {.post_id = entry->post_id, .revision = entry->revision, .channel = entry->channel, .state = ""};
    if (missed == NULL) return;
    posting_answer_lines_put_wait_head(buf, &head);
    posting_view_append_missed(buf, facts, missed);
    posting_view_put_alert_action(buf, facts, missed);
    posting_facts_put_wait_tail(buf, facts, entry);
}

lost_words_step posting_facts_wait_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const lost_words_step moved = posting_facts_wait_stand_step(facts, entry);
    lost_words_step step;
    if (moved.action != NULL) return moved;
    step = posting_facts_next(facts, entry);
    if (strcmp(step.action, "edit") == 0 && post_known_is_kept(&books, entry)) step.action = "show";
    return step;
}

static lost_words_step posting_facts_group_step(const posting_view_facts *facts, const posts_entry *entry, uint8_t group) {
    if (group == POSTING_VIEW_GROUP_NOWHERE) {
        return entry->state == EDITORIAL_POST_STALE_STATE ? posting_facts_wait_step(facts, entry) : (lost_words_step){.action = "route_ids_set"};
    }
    if (group == POSTING_VIEW_GROUP_HELD_BACK) return posting_facts_held_step(facts, entry);
    if (group == POSTING_VIEW_GROUP_QUIET) return posting_facts_quiet_step(facts, entry);
    if (group == POSTING_VIEW_GROUP_MISSED) return posting_facts_missed_step(facts, entry);
    if (group == POSTING_VIEW_GROUP_NOT_SENT) return posting_facts_not_sent_step(facts, entry);
    if (group == POSTING_VIEW_GROUP_HELD) return (lost_words_step){.action = "none"};
    return posting_facts_wait_step(facts, entry);
}

lost_words_step posting_facts_list_step(const posting_view_facts *facts, const posts_entry *entry) {
    size_t slot = entry == NULL || facts->posts == NULL ? POSTS_CAP : (size_t)(entry - facts->posts->entries);
    uint8_t group = slot < POSTS_CAP && facts->order != NULL ? facts->order->post_waits[slot] : POSTING_VIEW_GROUP_NONE;
    if (group == POSTING_VIEW_GROUP_NONE) return (lost_words_step){0};
    if (group == POSTING_VIEW_GROUP_BEGUN || posting_rows_too_late(facts, entry)) {
        return (lost_words_step){.action = "none", .todo = posting_lines_too_late_todo()};
    }
    return posting_facts_group_step(facts, entry, group);
}

static bool put_rule_wait(const posting_view_facts *facts, posting_view_buf *buf, const posts_entry *entry,
                          const lost_words_step *step) {
    lost_words_rule rule;
    size_t mark;
    if (!posting_facts_fill_rule_state(facts, entry, &rule)) return false;
    if (strcmp(step->action, "edit") == 0 || strcmp(step->action, "show") == 0) {
        return lost_words_rule_parts(buf, &rule);
    }
    mark = buf->used;
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    if (!lost_words_rule_why(buf, &rule)) {
        buf->used = mark;
        return false;
    }
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, step->todo);
    posting_view_buf_put_shut(buf, step->sends);
    return true;
}

static bool put_what_it_waits_for(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step kept = posting_facts_kept_step(facts, entry);
    if (kept.action == NULL) return false;
    posting_lines_put_todo(buf, lost_words_number(&kept), kept.todo, kept.sends);
    posting_view_buf_mark_step(buf, kept.action);
    return true;
}

static void put_wait_step(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const posting_when_plan *proposed) {
    const lost_words_step step = posting_facts_wait_step(facts, entry);
    if (!posting_facts_put_wait_stand(buf, facts, entry) &&
        (!posting_answer_lines_put_wait_step_part(buf, &step, entry) || !put_rule_wait(facts, buf, entry, &step))) {
        if (!put_what_it_waits_for(buf, facts, entry)) posting_facts_put_need_wait(buf, facts, entry, false);
    }
    posting_answer_lines_put_proposed(buf, proposed);
}

static bool posting_facts_format_wait_grouped(const posting_view_facts *facts, const posts_entry *entry,
                                              uint8_t group, posting_view_buf *buf) {
    const posting_answer_lines_wait_head head = {.post_id = entry->post_id, .revision = entry->revision,
        .channel = entry->channel, .state = posting_view_post_state_name(entry->state)};
    if (group != POSTING_VIEW_GROUP_NOWHERE && group != POSTING_VIEW_GROUP_HELD_BACK &&
        group != POSTING_VIEW_GROUP_QUIET && group != POSTING_VIEW_GROUP_NOT_SENT) return false;
    if (group == POSTING_VIEW_GROUP_HELD_BACK && posting_facts_is_too_long(facts, entry)) {
        posting_facts_put_long_row(buf, facts, entry, NULL);
        return true;
    }
    posting_answer_lines_put_wait_head(buf, &head);
    if (group == POSTING_VIEW_GROUP_NOWHERE) posting_facts_put_nowhere_row(buf, facts, entry);
    else if (group == POSTING_VIEW_GROUP_HELD_BACK) posting_facts_put_held_back(buf, facts, entry);
    else if (group == POSTING_VIEW_GROUP_QUIET) posting_facts_put_quiet_row(buf, facts, entry);
    else posting_facts_put_not_sent_row(buf, facts, entry);
    return true;
}

static void format_wait_post(const posting_view_facts *facts, const posts_entry *entry, const posting_when_plan *proposed,
                             posting_view_buf *buf) {
    const posting_answer_lines_wait_head head = {.post_id = entry->post_id, .revision = entry->revision,
        .channel = entry->channel, .state = posting_view_post_state_name(entry->state)};
    posting_answer_lines_put_wait_head(buf, &head);
    posting_answer_lines_append_stamp(buf, post_known_wait_stamp(entry));
    if (posting_rows_too_late(facts, entry)) posting_lines_put_too_late(buf);
    else put_wait_step(buf, facts, entry, proposed);
    if (entry->state == EDITORIAL_POST_SCHEDULED_STATE) posting_facts_stands(buf, facts, entry, STANDS_NOW_WHERE);
    posting_facts_put_wait_tail(buf, facts, entry);
}

static void put_against_a_rule(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const lost_words_step step = {.action = "show", .todo = "leave the channel as it is: this text does not go out any more, "
                                                            "and in a moment this row says what to change"};
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    (void)post_known_put_rule_why(&books, buf, posts_find(facts->posts, rec->post_id));
    posting_answer_lines_put_step(buf, &step, rec->post_id);
}

static const char *key_step_of(const posting_view_facts *facts, uint8_t channel) {
    const posting_alert_record *stop = posting_alerts_stop_of(facts->alerts, channel);
    if (stop == NULL || !posting_alerts_goes_on_alone(stop->kind, stop->reason)) return NULL;
    return posting_halt_step(stop->reason, stop->http_status);
}

static void put_run_again(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const uint32_t limit_s = post_known_limit_of(&books);
    const stopped_words_case item = {.post_id = rec->post_id,
                                     .key_step = key_step_of(facts, rec->channel),
                                     .limit_s = limit_s,
                                     .why = post_known_held_send(&books, rec, facts->now_utc),
                                     .channel = rec->channel, .is_change = rec->due_utc == 0,
                                     .is_quiet = posting_facts_goes_out_on_a_quiet_day(facts, rec),
                                     .is_always_quiet = posting_facts_all_days_quiet(facts, posts_find(facts->posts, rec->post_id)),
                                     .is_for_a_person = posting_facts_corrects_by_hand(facts, rec),
                                     .goes_no_more = posting_facts_goes_no_more(facts, rec),
                                     .has_begun = post_known_pub_has_begun(&books, rec, facts->now_utc),
                                     .is_late = rec->due_utc != 0 && posting_missed_is_late(rec->due_utc, facts->now_utc, limit_s)};
    buf->shut = posting_facts_send_gate(facts, rec->channel);
    posting_facts_mark_unread(buf, facts, rec->channel);
    stopped_words_put_step(buf, &item);
    buf->shut = 0u;
    posting_view_buf_drop_unread(buf);
    posting_view_buf_mark_step(buf, "none");
}

static void format_wait_stopped(const posting_view_facts *facts, const publications_record *rec,
                                posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    const posting_answer_lines_wait_head head = {.pub_id = rec->pub_id, .post_id = rec->post_id,
        .revision = rec->revision, .channel = rec->channel, .state = ""};
    posting_answer_lines_put_wait_head(buf, &head);
    if (post_known_held_deletion(&books, rec, facts->now_utc) != CHANGE_HELD_NOT) {
        posting_facts_put_leaving_wait(buf, facts, rec);
    } else if (post_known_append_stopped(&books, buf, rec->pub_id, facts->now_utc)) {
        if (posting_facts_breaks_a_rule(facts, rec)) put_against_a_rule(buf, facts, rec);
        else put_run_again(buf, facts, rec);
    }
    posting_facts_put_wait_tail(buf, facts, posts_find(facts->posts, rec->post_id));
}

static bool format_wait_seen_not_found(const posting_view_facts *facts, const publications_record *rec,
                                       posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    if (!post_known_put_seen_row(&books, buf, rec)) return false;
    posting_facts_put_wait_tail(buf, facts, posts_find(facts->posts, rec->post_id));
    return true;
}

static bool format_wait_long(const posting_view_facts *facts, const publications_record *rec, posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (rec->state == EDITORIAL_PUB_LIVE_STATE || entry == NULL || entry->revision != rec->revision) return false;
    if (rec->state == EDITORIAL_PUB_FAILED_STATE ? !post_known_failed_too_long(&books, rec) : !posting_facts_is_too_long(facts, entry)) {
        return false;
    }
    posting_facts_put_long_row(buf, facts, entry, rec);
    return true;
}

static void format_wait_pub(const posting_view_facts *facts, const publications_record *rec,
                            posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    const posting_answer_lines_wait_head head = {.pub_id = rec->pub_id, .post_id = rec->post_id,
        .revision = rec->revision, .channel = rec->channel, .state = posting_view_pub_state_name(rec->state)};
    const post_known_wait wait = {.now_utc = facts->now_utc,
        .is_pack = facts->order->pub_waits[rec - facts->pubs->records] == POSTING_VIEW_GROUP_PACKS ? 1u : 0u};
    if (format_wait_seen_not_found(facts, rec, buf) || format_wait_long(facts, rec, buf)) return;
    if (post_known_held_group(&books, rec, facts->now_utc) != POSTING_VIEW_GROUP_NONE) {
        format_wait_stopped(facts, rec, buf);
        return;
    }
    posting_answer_lines_put_wait_head(buf, &head);
    post_known_put_wait_step(&books, buf, rec, &wait);
    post_known_put_pub_reason(&books, buf, rec);
    posting_facts_put_wait_tail(buf, facts, posts_find(facts->posts, rec->post_id));
}

static void put_missing(const posting_view_facts *facts, const posts_entry *held, uint32_t count, posting_view_buf *buf) {
    const posting_facts_missing missing = posting_facts_missing_beside(facts, held);
    const post_known_books books = posting_facts_books(facts);
    size_t mark;
    posting_answer_lines_put_wait_missing(buf, &missing.step, missing.post_id, count);
    if (strcmp(missing.step.action, "edit") != 0) return;
    mark = buf->used;
    posting_view_buf_cstr(buf, "; ");
    if (!post_known_put_rule_why(&books, buf, posts_find(facts->posts, missing.post_id))) buf->used = mark;
}

static void format_wait_held(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    const post_known_books books = posting_facts_books(facts);
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(facts, entry, &counts) ||
        !posting_view_facts_pub_id(entry, pub_id)) return;
    posting_lines_put_wait_ids(buf, pub_id, entry->post_id);
    posting_lines_put_wait_head(buf, entry->revision, entry->channel, "held");
    put_missing(facts, entry, counts.blocking, buf);
    posting_answer_lines_put_held_reason_head(buf, counts.approved, counts.total);
    post_known_put_nowhere_note(&books, buf, entry);
    posting_facts_put_wait_tail(buf, facts, entry);
}

void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_order_key *item, const posting_when_plan *proposed,
                                posting_view_buf *buf) {
    if (item->kind == POSTING_VIEW_ROW_PUB) {
        format_wait_pub(facts, &facts->pubs->records[item->slot], buf);
    } else if (item->kind == POSTING_VIEW_ROW_HELD) {
        format_wait_held(facts, &facts->posts->entries[item->slot], buf);
    } else if (posting_view_is_missed_post(facts, &facts->posts->entries[item->slot])) {
        format_wait_missed(facts, &facts->posts->entries[item->slot], buf);
    } else if (!posting_facts_format_wait_grouped(facts, &facts->posts->entries[item->slot],
                                                    facts->order->post_waits[item->slot], buf)) {
        format_wait_post(facts, &facts->posts->entries[item->slot], proposed, buf);
    }
}
