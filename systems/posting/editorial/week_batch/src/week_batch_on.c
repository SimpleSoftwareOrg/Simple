#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

static rules_state *plan_room(ev_out *out) {
    uint32_t bytes = 0u;
    void *room = ev_scratch(out, &bytes);
    return bytes < sizeof(rules_state) ? NULL : room;
}

static bool prepare_eval(const ev_view *view, const ev_head *head, ev_out *out, week_batch_eval *eval) {
    memset(eval, 0, sizeof *eval);
    eval->scan.posts = week_batch_read_posts(view);
    eval->scan.rules = week_batch_read_rules(view);
    eval->scan.content = week_batch_read_content(view);
    eval->scan.pubs = week_batch_read_pubs(view);
    eval->scan.schedule = week_batch_read_schedule(view);
    eval->batch = week_batch_read_state(view);
    eval->head = head;
    eval->out = out;
    eval->room = plan_room(out);
    if (eval->scan.posts == NULL || eval->scan.rules == NULL || eval->scan.content == NULL || eval->scan.pubs == NULL ||
        eval->scan.schedule == NULL || eval->batch == NULL) {
        return false;
    }
    eval->now_known = week_batch_time_utc(head->time_us, &eval->now_utc) ? 1u : 0u;
    eval->now_us = eval->now_known != 0u ? head->time_us : INT64_MIN;
    return true;
}

static void fill_post_override(week_batch_override *override, const week_batch_post_facts *facts) {
    memset(override, 0, sizeof *override);
    override->has_post = 1u;
    override->post_state = facts->state;
    override->revision = facts->revision;
    override->approved_us = facts->approved_us;
    memcpy(override->post_id, facts->post_id, EDITORIAL_ID_BYTES);
}

static void run_post_event(const ev_view *view, const ev_head *head, const week_batch_post_facts *facts,
                           ev_out *out) {
    week_batch_eval eval;
    week_batch_override override;
    fill_post_override(&override, facts);
    if (!prepare_eval(view, head, out, &eval)) {
        return;
    }
    eval.scan.override = &override;
    week_batch_run(&eval);
}

void week_batch_on_post_approved(const ev_view *view, const ev_head *head,
                                 const editorial_post_approved *event, ev_out *out) {
    week_batch_post_facts facts = {.post_id = event->post_id, .revision = event->revision,
                                   .state = EDITORIAL_POST_APPROVED_STATE, .approved_us = head->time_us};
    run_post_event(view, head, &facts, out);
}

void week_batch_on_post_stale(const ev_view *view, const ev_head *head,
                              const editorial_post_stale *event, ev_out *out) {
    week_batch_post_facts facts = {.post_id = event->post_id, .revision = event->revision,
                                   .state = EDITORIAL_POST_STALE_STATE, .approved_us = INT64_MIN};
    run_post_event(view, head, &facts, out);
}

void week_batch_on_post_rejected(const ev_view *view, const ev_head *head,
                                 const editorial_post_rejected *event, ev_out *out) {
    week_batch_post_facts facts = {.post_id = event->post_id, .revision = event->revision,
                                   .state = EDITORIAL_POST_REJECTED_STATE, .approved_us = INT64_MIN};
    run_post_event(view, head, &facts, out);
}

void week_batch_on_post_withdrawn(const ev_view *view, const ev_head *head,
                                  const editorial_post_withdrawn *event, ev_out *out) {
    week_batch_post_facts facts = {.post_id = event->post_id, .revision = event->revision,
                                   .state = EDITORIAL_POST_WITHDRAWN_STATE, .approved_us = INT64_MIN};
    run_post_event(view, head, &facts, out);
}

void week_batch_on_rule_set(const ev_view *view, const ev_head *head,
                            const editorial_rule_week_batch *event, ev_out *out) {
    week_batch_eval eval;
    week_batch_override override;
    memset(&override, 0, sizeof override);
    override.has_rule = 1u;
    override.rule_channel = event->channel;
    override.rule_enabled = event->enabled;
    if (!prepare_eval(view, head, out, &eval)) {
        return;
    }
    eval.scan.override = &override;
    week_batch_run(&eval);
}

void week_batch_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    week_batch_eval eval;
    if (!prepare_eval(view, head, out, &eval)) {
        return;
    }
    eval.tick = event;
    week_batch_run(&eval);
}
