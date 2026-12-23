#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"

static posting_view_buf words_of(const posting_ask_run *run) {
    return (posting_view_buf){.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
}

static bool still_open(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    schedule_req request = {.actor = POSTS_ACTOR_PERSON};
    schedule_result result;
    memcpy(request.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    request.fact.due_utc = due_utc;
    request.fact.revision = entry->revision;
    request.fact.channel = entry->channel;
    return schedule_request(run->facts.schedule, &request, &result);
}

static void emit_schedule_ok(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc,
                             const posting_view_buf *words) {
    editorial_schedule_wanted wanted = {.due_utc = due_utc, .revision = entry->revision,
                                        .channel = entry->channel, .actor = POSTS_ACTOR_PERSON};
    posting_ask_answer_spec spec = {.post_id = entry->post_id, .period_from_utc = due_utc,
                                    .revision = entry->revision, .count = entry->channel,
                                    .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED,
                                    .tail = words->data};
    memcpy(wanted.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (!posting_values_narrow_u16(words->used, &spec.tail_bytes)) return;
    if (!posting_ask_emit_schedule_wanted(run->out, &wanted)) return;
    posting_ask_emit_reply(run, &spec);
}

static bool waits_for_week(const posting_ask_run *run, const posts_entry *entry, int64_t *out_latest_utc) {
    week_batch_query query = {.posts = run->facts.posts, .rules = run->facts.rules, .batch = run->facts.week_batch,
                              .content = run->facts.content, .post_id = entry->post_id};
    week_batch_approvals approvals = {.now_us = run->now_us};
    week_batch_outlook outlook;
    week_batch_outlook_of(&query, &approvals, &outlook);
    *out_latest_utc = outlook.latest_utc;
    return outlook.kind == WEEK_BATCH_OUTLOOK_HELD;
}

static void answer_waiting(const posting_ask_run *run, const posts_entry *entry, int64_t latest_utc) {
    posting_ask_answer_spec spec = {.post_id = entry->post_id, .period_to_utc = latest_utc,
                                    .revision = entry->revision, .count = entry->channel,
                                    .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

static schedule_choice_facts choice_facts(const posting_ask_run *run) {
    return (schedule_choice_facts){.rules = run->facts.rules, .posts = run->facts.posts, .pubs = run->facts.pubs,
                                   .schedule = run->facts.schedule, .room = &run->scratch->when_room};
}

static bool utc_is_after_start(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    schedule_choice_facts facts = choice_facts(run);
    schedule_choice_wish ask = {.entry = entry, .now_us = run->now_us, .due_utc = due_utc, .form = POSTING_WHEN_FORM_UTC};
    posting_view_buf words = words_of(run);
    posting_when_place place = posting_ask_place_of(&run->facts, entry);
    if (!schedule_choice_refuses_utc(&facts, &ask, &run->scratch->when_answer)) return false;
    posting_when_say(&words, &place, &run->scratch->when_answer);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
    return true;
}

static void schedule_utc(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    posting_view_buf words = words_of(run);
    posting_when_answer *answer = &run->scratch->when_answer;
    posting_when_place place = posting_ask_place_of(&run->facts, entry);
    bool is_open = still_open(run, entry, due_utc);
    if (is_open && utc_is_after_start(run, entry, due_utc)) return;
    *answer = (posting_when_answer){.due = schedule_choice_moment(run->facts.rules, due_utc),
                                    .now_utc = run->now_us / 1000000, .form = POSTING_WHEN_FORM_UTC};
    if (is_open && run->now_us >= 0) {
        if (posting_when_too_late(&words, answer, schedule_missed_limit(run->facts.schedule))) {
            posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
            return;
        }
        if (answer->due.is_local != 0) posting_when_say(&words, &place, answer);
    }
    emit_schedule_ok(run, entry, due_utc, &words);
}

static void schedule_chosen(const posting_ask_run *run, const posts_entry *entry, const posting_request_time *wish) {
    posting_view_buf words = words_of(run);
    schedule_choice_facts facts = choice_facts(run);
    schedule_choice_wish ask = {.entry = entry, .now_us = run->now_us, .local = wish->local, .form = wish->form};
    posting_when_place place = posting_ask_place_of(&run->facts, entry);
    posting_when_answer *answer = &run->scratch->when_answer;
    schedule_choice_make(&facts, &ask, answer);
    posting_when_say(&words, &place, answer);
    if (answer->outcome != POSTING_WHEN_OK) {
        posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
        return;
    }
    emit_schedule_ok(run, entry, answer->due.utc, &words);
}

static void refuse_state(const posting_ask_run *run, const posts_entry *entry) {
    posting_view_buf words = words_of(run);
    approval_words_post post = posting_ask_words_post(run, entry);
    bool closed = entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_WITHDRAWN_STATE;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE && approval_words_event_hidden(&post)) closed = false;
    if (!closed && posting_ask_say_approval(run, entry, "Not planned: ")) return;
    posting_when_say_state(&words, entry->state, entry->reason);
    posting_ask_refuse_saying(run, entry->post_id, run->scratch->rejected.reason, &words);
}

static uint8_t closed_way(const schedule_entry *plan) {
    return plan != NULL && plan->fired != 0 ? POSTING_WHEN_CLOSED_SENT : POSTING_WHEN_CLOSED_UNKNOWN;
}

static bool plan_is_closed(const posting_ask_run *run, const posts_entry *entry, const posting_request_time *wish) {
    if (still_open(run, entry, wish->due_utc)) return false;
    return wish->form != POSTING_WHEN_FORM_UTC ||
           closed_way(schedule_find(run->facts.schedule, entry->post_id)) == POSTING_WHEN_CLOSED_SENT;
}

static void refuse_closed(const posting_ask_run *run, const posts_entry *entry, bool is_change) {
    const schedule_entry *plan = schedule_find(run->facts.schedule, entry->post_id);
    posting_when_moment due = schedule_choice_moment(run->facts.rules, plan == NULL ? 0 : plan->due_utc);
    posting_view_buf words = words_of(run);
    posting_when_say_closed(&words, is_change ? POSTING_WHEN_CLOSED_CHANGE : closed_way(plan), &due);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, &words);
}

static bool post_may_be_scheduled(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    posts_schedule_req req = {.actor = POSTS_ACTOR_PERSON};
    editorial_post_scheduled fact;
    memcpy(req.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    req.fact.due_utc = due_utc;
    req.fact.revision = entry->revision;
    req.fact.channel = entry->channel;
    return posts_schedule(run->facts.posts, &req, &fact, &run->scratch->rejected);
}

static void schedule_approved(const posting_ask_run *run, const posts_entry *entry, const posting_request_time *wish) {
    int64_t latest_utc = 0;
    uint8_t least = 0u;
    approval_words_post post = posting_ask_words_post(run, entry);
    if (!approval_words_may_plan(&post, &run->scratch->approval)) {
        (void)posting_ask_say_approval(run, entry, "Not planned: ");
    } else if (run->scratch->approval.edits_live == 0 && posting_ask_pictures_missing(&run->facts, entry, &least)) {
        posting_ask_refuse_pictures(run, wish->post_id);
    } else if (publications_is_held_change(run->facts.pubs, entry)) {
        refuse_closed(run, entry, true);
    } else if (plan_is_closed(run, entry, wish)) {
        refuse_closed(run, entry, false);
    } else if (wish->form == POSTING_WHEN_FORM_UTC) {
        schedule_utc(run, entry, wish->due_utc);
    } else if (wish->form == POSTING_WHEN_FORM_RHYTHM && waits_for_week(run, entry, &latest_utc)) {
        answer_waiting(run, entry, latest_utc);
    } else {
        schedule_chosen(run, entry, wish);
    }
}

static void finish_schedule(const posting_ask_run *run, const posting_request_time *wish) {
    const posts_entry *entry = posts_find(run->facts.posts, wish->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, wish->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
    } else if (post_may_be_scheduled(run, entry, wish->due_utc)) {
        if (!posting_ask_match_first(run, entry)) schedule_approved(run, entry, wish);
    } else if (wish->form == POSTING_WHEN_FORM_UTC) {
        posting_ask_refuse(run, wish->post_id, POSTING_OUTCOME_REFUSED, run->scratch->rejected.reason);
    } else {
        refuse_state(run, entry);
    }
}

static void refuse_words(const posting_ask_run *run, uint8_t reason, const char *text) {
    posting_view_buf words = words_of(run);
    posting_view_buf_cstr(&words, text);
    posting_ask_refuse_saying(run, NULL, reason, &words);
}

void posting_ask_do_schedule(const posting_ask_run *run) {
    posting_request_time wish;
    posting_request_time_read read = posting_request_read_time(run->reader, &wish);
    if (read == POSTING_REQUEST_TIME_OK) {
        finish_schedule(run, &wish);
    } else if (read == POSTING_REQUEST_TIME_BOTH) {
        refuse_words(run, POSTING_REASON_BAD_ARGS, "Refused: give at or due_utc, not both.");
    } else {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}
