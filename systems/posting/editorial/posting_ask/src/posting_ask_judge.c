#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static week_batch_outlook leaves_of(const posting_ask_run *run, const posts_entry *entry) {
    const week_batch_query query = {.posts = run->facts.posts, .rules = run->facts.rules, .batch = run->facts.week_batch,
                                    .content = run->facts.content, .post_id = entry->post_id};
    const week_batch_approvals approvals = {.post_ids = &entry->post_id, .room = &run->scratch->when_room, .now_us = run->now_us, .count = 1u};
    week_batch_outlook leaves;
    week_batch_outlook_of(&query, &approvals, &leaves);
    return leaves;
}

static uint8_t waits_for(const posting_ask_run *run, const posts_entry *entry) {
    const publications_channel *channel = publications_channel_of(run->facts.pubs, entry->channel);
    return approval_words_waits_flags(channel == NULL || channel->enabled == 0,
                                      posting_alerts_stop_of(run->facts.alerts, entry->channel) != NULL,
                                      posting_alerts_switched_off(run->facts.alerts, entry->channel));
}

static void note_pause(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    const int64_t now_utc = run->now_us / 1000000;
    const uint64_t left_s = posting_stops_pause_left_s(&run->facts.alerts->stops, entry->channel, now_utc);
    if (!approval_words_note_pause(&found->post.will, left_s)) return;
    found->leaves = (week_batch_outlook){.kind = WEEK_BATCH_OUTLOOK_PLANNED, .due_utc = now_utc + (int64_t)left_s};
}

static uint8_t time_of(const posting_ask_run *run, const posts_entry *entry) {
    const schedule_choice_facts facts = posting_ask_choice_facts(run);
    const schedule_choice_wish wish = {.entry = entry, .now_us = run->now_us, .form = POSTING_WHEN_FORM_RHYTHM};
    schedule_choice_make(&facts, &wish, &run->scratch->when_answer);
    return (uint8_t)run->scratch->when_answer.outcome;
}

static int32_t day_of(const posting_ask_run *run, int64_t utc) {
    return utc == 0 ? 0 : rules_local_day(&run->facts.rules->zone, utc);
}

static void find_due(const posting_ask_run *run, posting_ask_outlook *found) {
    const week_batch_outlook *leaves = &found->leaves;
    approval_words_will *will = &found->post.will;
    if (leaves->kind == WEEK_BATCH_OUTLOOK_NONE) {
        if (will->time == POSTING_WHEN_OK) found->due = run->scratch->when_answer.due;
    } else {
        found->due.utc = leaves->kind == WEEK_BATCH_OUTLOOK_HELD ? leaves->whole_utc : leaves->due_utc;
        found->due = schedule_choice_moment(run->facts.rules, found->due.utc);
        will->last_day = leaves->kind == WEEK_BATCH_OUTLOOK_NO_TIME ? 0 : day_of(run, leaves->latest_utc);
    }
    will->day = day_of(run, found->due.utc);
}

static void hold_rules(const posting_ask_run *run, const posts_entry *entry, approval_words_will *will) {
    const rules_setup_ask ask = {.event_id = entry->event_id, .channel = entry->channel,
                                 .window_days = drafting_window_days(run->facts.drafting),
                                 .late_limit_s = posting_missed_limit(run->facts.alerts->missed_limit_s)};
    rules_setup_sum(run->facts.rules, &ask, will->rules);
}

static void will_send(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    const uint8_t leaves = found->leaves.kind;
    uint16_t route_id = 0;
    const approval_words_send send = {
        .by_itself = leaves == WEEK_BATCH_OUTLOOK_HELD || leaves == WEEK_BATCH_OUTLOOK_PLANNED ? 1u : 0u,
        .no_time = leaves == WEEK_BATCH_OUTLOOK_NO_TIME ? 1u : 0u,
        .no_leaves = leaves == WEEK_BATCH_OUTLOOK_NONE ? 1u : 0u,
        .entry_state = entry->state,
        .time_outcome = leaves == WEEK_BATCH_OUTLOOK_NONE && entry->state == EDITORIAL_POST_DRAFT ? time_of(run, entry) : 0u,
        .is_api = schedule_channel_mode(run->facts.schedule, entry->channel) == EDITORIAL_MODE_API ? 1u : 0u,
        .waits = waits_for(run, entry),
        .no_place = posting_content_has_no_place(run->facts.content, entry->post_id, &route_id) ? 1u : 0u,
        .older_live = run->scratch->gate.approval.older_live,
    };
    found->post.will = approval_words_will_send(&send);
    find_due(run, found);
    hold_rules(run, entry, &found->post.will);
}

static void see_week(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    if (run->facts.alerts == NULL) return;
    const week_watch_state *week = &run->facts.alerts->week;
    if (!week_watch_sheet_sum(week, entry->post_id, run->now_us / 1000000, &run->scratch->week_room)) return;
    found->post.week_sum = run->scratch->week_room.sum;
}

static bool channel_holds_edit(const posting_ask_run *run, uint8_t channel) {
    uint8_t service = run->facts.content->channels[channel - 1u].desc.service;
    return service == CHANNELS_SERVICE_BROADCAST || service == CHANNELS_SERVICE_PHOTO_NET;
}

static approval_words_will refuse_will(const posting_ask_run *run, const posts_entry *entry, uint8_t why, bool may) {
    const publications_channel *channel = publications_channel_of(run->facts.pubs, entry->channel);
    const core_str_t text = posts_text_of(run->facts.posts, entry->post_id);
    const bool is_too_long = posting_answer_lines_text_too_long(run->facts.content, entry, text, channel == NULL ? 0u : channel->mode);
    return posting_answer_lines_refuse_will(why, may, is_too_long);
}

static void judge(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    posting_content_approval *approval = &run->scratch->gate.approval;
    uint8_t why = POSTING_REASON_APPROVAL_REFUSED;
    bool may;
    *found = (posting_ask_outlook){.post = posting_ask_words_post_of(&run->facts, entry), .leaves = leaves_of(run, entry)};
    see_week(run, entry, found);
    may = approval_words_may_approve(&found->post, approval);
    if (entry->state != EDITORIAL_POST_DRAFT && approval->approve_again == 0) return;
    if (may) why = posting_ask_gates(run, entry);
    if (why != POSTING_REASON_OK) {
        found->post.will = refuse_will(run, entry, why, may);
    } else if (approval->edits_live != 0) {
        found->post.will = approval_words_will_change(channel_holds_edit(run, entry->channel), found->post.next.hold, waits_for(run, entry));
        note_pause(run, entry, found);
    } else if (approval->older_live != 0 && approval->older_live != POSTING_CONTENT_LIVE_LEAVING) {
        found->post.will = approval_words_will_keep(&found->post);
    } else {
        will_send(run, entry, found);
    }
}

const posting_ask_outlook *posting_ask_judge(const posting_ask_run *run, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    posting_ask_outlook *found = &run->scratch->after;
    judge(run, entry, found);
    found->post.will.takes_back = pub_follow_left_deletion(&facts, entry);
    found->post.will.is_missing = posting_ask_correction_lost_of(&run->facts, &run->scratch->gate.approval, entry) ? 1u : 0u;
    return found;
}

static const call_request SOMEBODY = {.ticket = {.person = 1u}};

const posting_ask_outlook *posting_ask_after_approve(const posting_ask_facts *facts, posting_ask_scratch *scratch, const posts_entry *entry,
                                                     int64_t now_us) {
    const posting_ask_run run = {.call = &SOMEBODY, .now_us = now_us, .facts = *facts, .scratch = scratch};
    return posting_ask_judge(&run, entry);
}
