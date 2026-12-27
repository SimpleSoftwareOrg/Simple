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
    uint8_t waits = APPROVAL_WORDS_WAITS_NOT;
    if (channel == NULL || channel->enabled == 0) waits |= APPROVAL_WORDS_WAITS_CHANNEL;
    if (posting_alerts_stop_of(run->facts.alerts, entry->channel) != NULL) waits |= APPROVAL_WORDS_WAITS_STOPPED;
    if (posting_alerts_switched_off(run->facts.alerts, entry->channel)) waits |= APPROVAL_WORDS_WAITS_SWITCH;
    return waits;
}

static bool cannot_change(const posting_content_channel *channel) {
    return channel->desc.service == CHANNELS_SERVICE_BROADCAST || channel->desc.service == CHANNELS_SERVICE_PHOTO_NET;
}

static approval_words_will will_change(const posting_ask_run *run, const posts_entry *entry, pub_follow_hold hold) {
    if (cannot_change(&run->facts.content->channels[entry->channel - 1u])) hold = PUB_FOLLOW_HOLD_CHANNEL;
    if (hold != PUB_FOLLOW_HOLD_NONE) return (approval_words_will){.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = hold};
    return (approval_words_will){.kind = APPROVAL_WORDS_CHANGES, .waits = waits_for(run, entry)};
}

static void note_pause(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    const int64_t now_utc = run->now_us / 1000000;
    const uint64_t left_s = posting_stops_pause_left_s(&run->facts.alerts->stops, entry->channel, now_utc);
    if (left_s == 0 || found->post.will.kind != APPROVAL_WORDS_CHANGES) return;
    found->post.will.waits |= APPROVAL_WORDS_WAITS_PAUSE;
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
    const bool by_itself = leaves == WEEK_BATCH_OUTLOOK_HELD || leaves == WEEK_BATCH_OUTLOOK_PLANNED;
    approval_words_will will = {.kind = by_itself ? APPROVAL_WORDS_GOES_OUT : APPROVAL_WORDS_NEEDS_SCHEDULE, .waits = APPROVAL_WORDS_WAITS_PERSON};
    if (leaves == WEEK_BATCH_OUTLOOK_NO_TIME) will.time = POSTING_WHEN_NO_TIME_LEFT;
    if (leaves == WEEK_BATCH_OUTLOOK_NONE) will.time = entry->state == EDITORIAL_POST_DRAFT ? time_of(run, entry) : POSTING_WHEN_NO_CLOCK;
    if (schedule_channel_mode(run->facts.schedule, entry->channel) == EDITORIAL_MODE_API) {
        will.waits = waits_for(run, entry);
        if (posting_content_has_no_place(run->facts.content, entry->post_id, &route_id)) will.waits |= APPROVAL_WORDS_WAITS_PLACE;
    }
    if (run->scratch->approval.older_live == POSTING_CONTENT_LIVE_LEAVING) will.waits |= APPROVAL_WORDS_WAITS_OLD;
    found->post.will = will;
    find_due(run, found);
    hold_rules(run, entry, &found->post.will);
}

static void see_week(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    if (run->facts.alerts == NULL) return;
    if (!week_watch_sheet_sum(&run->facts.alerts->week, entry->post_id, run->now_us / 1000000, found->week_sum)) return;
    found->post.week_sum = found->week_sum;
}

static approval_words_will will_keep(const approval_words_post *post) {
    const bool is_posted = post->next.hold == PUB_FOLLOW_HOLD_POSTED;
    return (approval_words_will){.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = is_posted ? PUB_FOLLOW_HOLD_POSTED : PUB_FOLLOW_HOLD_CHANNEL};
}

static void judge(const posting_ask_run *run, const posts_entry *entry, posting_ask_outlook *found) {
    posting_content_approval *approval = &run->scratch->approval;
    uint8_t why = POSTING_REASON_APPROVAL_REFUSED;
    bool may;
    *found = (posting_ask_outlook){.post = posting_ask_words_post(run, entry), .leaves = leaves_of(run, entry)};
    see_week(run, entry, found);
    may = approval_words_may_approve(&found->post, approval);
    if (entry->state != EDITORIAL_POST_DRAFT && approval->approve_again == 0) return;
    if (may) why = posting_ask_gates(run, entry);
    if (why != POSTING_REASON_OK) {
        found->post.will = (approval_words_will){.kind = APPROVAL_WORDS_CANNOT, .why = why, .is_lost = may && why == POSTING_REASON_APPROVAL_REFUSED ? 1u : 0u};
    } else if (approval->edits_live != 0) {
        found->post.will = will_change(run, entry, found->post.next.hold);
        note_pause(run, entry, found);
    } else if (approval->older_live != 0 && approval->older_live != POSTING_CONTENT_LIVE_LEAVING) {
        found->post.will = will_keep(&found->post);
    } else {
        will_send(run, entry, found);
    }
}

const posting_ask_outlook *posting_ask_judge(const posting_ask_run *run, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    posting_ask_outlook *found = &run->scratch->after;
    judge(run, entry, found);
    found->post.will.takes_back = pub_follow_left_deletion(&facts, entry);
    found->post.will.is_missing = posting_ask_correction_is_lost(run, entry) ? 1u : 0u;
    return found;
}

static const call_request SOMEBODY = {.ticket = {.person = 1u}};

const posting_ask_outlook *posting_ask_after_approve(const posting_ask_facts *facts, posting_ask_scratch *scratch, const posts_entry *entry,
                                                     int64_t now_us) {
    const posting_ask_run run = {.call = &SOMEBODY, .now_us = now_us, .facts = *facts, .scratch = scratch};
    return posting_ask_judge(&run, entry);
}

bool posting_ask_refuses(const posting_ask_facts *facts, posting_ask_scratch *scratch, const posts_entry *entry, int64_t now_us) {
    const posting_ask_run run = {.call = &SOMEBODY, .now_us = now_us, .facts = *facts, .scratch = scratch};
    const approval_words_post post = posting_ask_words_post(&run, entry);
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (!approval_words_may_approve(&post, &scratch->approval)) return true;
    return posting_ask_gates(&run, entry) != POSTING_REASON_OK || !approval_words_sheet_hash(&post, &scratch->approval, hash);
}
