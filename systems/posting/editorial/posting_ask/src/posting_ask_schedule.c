#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

static posting_view_buf words_of(const posting_ask_run *run) {
    return (posting_view_buf){.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
}

static void emit_schedule_ok(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc, const posting_view_buf *words) {
    editorial_schedule_wanted wanted = {.due_utc = due_utc, .revision = entry->revision, .channel = entry->channel, .actor = POSTS_ACTOR_PERSON};
    posting_ask_answer_spec spec = {.post_id = entry->post_id, .period_from_utc = due_utc, .revision = entry->revision, .count = entry->channel,
                                    .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED, .tail = words->data};
    memcpy(wanted.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (words->overflow || !posting_values_narrow_u16(words->used, &spec.tail_bytes)) spec.tail_bytes = 0u;
    if (!posting_ask_emit_schedule_wanted(run->out, &wanted)) return;
    posting_ask_emit_reply(run, &spec);
}

schedule_choice_facts posting_ask_choice_facts(const posting_ask_run *run) {
    return (schedule_choice_facts){.rules = run->facts.rules, .posts = run->facts.posts, .pubs = run->facts.pubs,
                                   .schedule = run->facts.schedule, .room = &run->scratch->when_room};
}

static bool utc_is_after_start(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    schedule_choice_facts facts = posting_ask_choice_facts(run);
    schedule_choice_wish ask = {.entry = entry, .now_us = run->now_us, .due_utc = due_utc, .form = POSTING_WHEN_FORM_UTC};
    posting_view_buf words = words_of(run);
    posting_when_place place = posting_ask_place_of(&run->facts, entry);
    if (!schedule_choice_refuses_utc(&facts, &ask, &run->scratch->when_answer)) return false;
    posting_when_say(&words, &place, &run->scratch->when_answer);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
    return true;
}

static void posting_ask_say_with_promise(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    posting_when_answer *answer = &run->scratch->when_answer;
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = answer->due.utc, .channel = entry->channel};
    const posting_when_place place = posting_ask_place_of(&run->facts, entry);
    answer->promise = posting_ask_promise_of(run, &plan);
    words->overflow = answer->promise == NULL;
    if (!words->overflow) posting_when_say(words, &place, answer);
    answer->promise = NULL;
}

static bool waits_for_week(const posting_ask_run *run, const posts_entry *entry, int64_t *out_latest_utc) {
    const week_batch_query query = {.posts = run->facts.posts, .rules = run->facts.rules, .batch = run->facts.week_batch,
                                    .content = run->facts.content, .post_id = entry->post_id};
    return week_batch_waits(&query, run->now_us, out_latest_utc);
}

static void answer_waiting(const posting_ask_run *run, const posts_entry *entry, int64_t latest_utc) {
    const posting_ask_answer_spec spec = {.post_id = entry->post_id, .period_to_utc = latest_utc, .revision = entry->revision,
                                          .count = entry->channel, .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

static void schedule_utc(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    posting_view_buf words = words_of(run);
    posting_when_answer *answer = &run->scratch->when_answer;
    bool is_open = schedule_choice_is_open(run->facts.schedule, entry, due_utc);
    if (is_open && utc_is_after_start(run, entry, due_utc)) return;
    *answer = (posting_when_answer){.due = schedule_choice_moment(run->facts.rules, due_utc), .now_utc = run->now_us / 1000000, .form = POSTING_WHEN_FORM_UTC};
    if (is_open && run->now_us >= 0) {
        if (posting_when_too_late(&words, answer, schedule_missed_limit(run->facts.schedule))) {
            posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
            return;
        }
        posting_ask_say_with_promise(run, entry, &words);
    }
    emit_schedule_ok(run, entry, due_utc, &words);
}

static void schedule_chosen(const posting_ask_run *run, const posts_entry *entry, const posting_request_time *wish) {
    posting_view_buf words = words_of(run);
    schedule_choice_facts facts = posting_ask_choice_facts(run);
    schedule_choice_wish ask = {.entry = entry, .now_us = run->now_us, .local = wish->local, .form = wish->form};
    posting_when_answer *answer = &run->scratch->when_answer;
    schedule_choice_make(&facts, &ask, answer);
    if (answer->outcome != POSTING_WHEN_OK) {
        const posting_when_place place = posting_ask_place_of(&run->facts, entry);
        posting_when_say(&words, &place, answer);
        posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_TIME_REFUSED, &words);
        return;
    }
    posting_ask_say_with_promise(run, entry, &words);
    emit_schedule_ok(run, entry, answer->due.utc, &words);
}

static bool say_plan_approval(const posting_ask_run *run, const posts_entry *entry) {
    posting_view_buf words = words_of(run);
    if (!schedule_choice_all_days_quiet(run->facts.rules, run->facts.content, entry, run->now_us / 1000000) ||
        posting_ask_correction_lost_of(&run->facts, &run->scratch->gate.approval, entry)) return posting_ask_say_approval(run, entry, "Not planned: ");
    if (!approval_words_refuse_quiet(&words, &posting_ask_judge(run, entry)->post, "Not planned: ", &run->scratch->gate.approval)) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_APPROVAL_REFUSED, &words);
    return true;
}

static void refuse_state(const posting_ask_run *run, const posts_entry *entry) {
    posting_view_buf words = words_of(run);
    const uint8_t reason = run->scratch->gate.rejected.reason;
    run->scratch->after.post = posting_ask_words_post_of(&run->facts, entry);
    const bool closed = entry->state == EDITORIAL_POST_DRAFT || approval_words_stays_withdrawn(&run->scratch->after.post);
    if (!closed && say_plan_approval(run, entry)) return;
    approval_words_say_schedule_state(&words, &run->scratch->after.post, &run->scratch->gate.approval,
                                      schedule_choice_all_days_quiet(run->facts.rules, run->facts.content, entry, run->now_us / 1000000));
    posting_ask_refuse_saying(run, entry->post_id, reason, &words);
}

static void refuse_closed(const posting_ask_run *run, const posts_entry *entry) {
    const schedule_entry *plan = schedule_find(run->facts.schedule, entry->post_id);
    posting_when_moment due = schedule_choice_moment(run->facts.rules, plan == NULL ? 0 : plan->due_utc);
    posting_view_buf words = words_of(run);
    posting_when_say_closed(&words, schedule_choice_closed_way(plan), &due);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, &words);
}

static bool refuse_what_is_online(const posting_ask_run *run, const posts_entry *entry) {
    const publications_record *online;
    posting_when_moment live;
    posting_view_buf words = words_of(run);
    if (!posting_out_is_online(run->facts.content, entry->post_id)) return false;
    online = pub_follow_online_of(run->facts.pubs, run->facts.content, entry);
    live = schedule_choice_moment(run->facts.rules, online == NULL ? 0 : online->live_utc);
    posting_when_say_closed(&words, POSTING_WHEN_CLOSED_ONLINE, &live);
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, &words);
    return true;
}

static bool refuse_held_back(const posting_ask_run *run, const posts_entry *entry) {
    posting_view_buf words = words_of(run);
    run->scratch->after.post = posting_ask_words_post_of(&run->facts, entry);
    if (posting_ask_refuse_lost_change(run, entry->post_id)) return true;
    if (run->scratch->after.post.next.typed.len != 0u ||
        !held_words_refuse(&words, run->facts.content, entry->post_id, "Not planned: ")) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_APPROVAL_REFUSED, &words);
    return true;
}

static bool refuse_unplannable(const posting_ask_run *run, const posts_entry *entry) {
    if (refuse_held_back(run, entry) || refuse_what_is_online(run, entry)) return true;
    if (approval_words_may_plan(&run->scratch->after.post, &run->scratch->gate.approval)) return false;
    (void)say_plan_approval(run, entry);
    return true;
}

static void schedule_approved(const posting_ask_run *run, const posts_entry *entry, const posting_request_time *wish) {
    int64_t latest_utc = 0;
    uint8_t least = 0u;
    if (refuse_unplannable(run, entry)) return;
    if (run->scratch->gate.approval.edits_live == 0 && need_words_pictures_missing(run->facts.content, entry, &least)) {
        posting_ask_refuse_pictures(run, wish->post_id);
    } else if (schedule_choice_is_closed(run->facts.schedule, entry, wish->due_utc, wish->form)) {
        refuse_closed(run, entry);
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
    } else if (approval_words_is_being_sent(run->facts.content, entry->post_id, entry->state, entry->revision)) {
        (void)say_plan_approval(run, entry);
    } else if (schedule_choice_may_plan(run->facts.posts, entry, wish->due_utc, &run->scratch->gate.rejected)) {
        schedule_approved(run, entry, wish);
    } else if (entry->state == EDITORIAL_POST_STALE_STATE && refuse_what_is_online(run, entry)) {
        return;
    } else if (wish->form == POSTING_WHEN_FORM_UTC) {
        posting_ask_refuse(run, wish->post_id, POSTING_OUTCOME_REFUSED, run->scratch->gate.rejected.reason);
    } else {
        refuse_state(run, entry);
    }
}

void posting_ask_do_schedule(const posting_ask_run *run) {
    posting_request_time wish;
    posting_request_time_read read = posting_request_read_time(run->reader, &wish);
    if (read == POSTING_REQUEST_TIME_OK) {
        finish_schedule(run, &wish);
    } else if (read == POSTING_REQUEST_TIME_BOTH) {
        posting_view_buf words = words_of(run);
        posting_view_buf_cstr(&words, "Refused: give at or due_utc, not both.");
        posting_ask_refuse_saying(run, NULL, POSTING_REASON_BAD_ARGS, &words);
    } else {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}
