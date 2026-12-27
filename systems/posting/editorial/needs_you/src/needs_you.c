#include <limits.h>
#include <stdbool.h>
#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/needs_you/needs_you.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/week_batch/week_batch_leaves.h"

enum {
    NEEDS_YOU_FLAG_TOTAL = 1u,
    NEEDS_YOU_FLAG_SOON = 2u,
    NEEDS_YOU_FLAG_MISSED = 4u
};

typedef struct needs_you_hit {
    const posts_entry *entry;
    int64_t due_utc;
    uint8_t channel;
    uint8_t has_post;
    uint8_t force_missed;
    uint8_t is_soon;
    uint8_t is_missed;
    uint8_t reserved[3];
    const uint8_t *post_id;
} needs_you_hit;

static const int64_t NEEDS_YOU_MICROS = 1000000;

static bool needs_you_facts_ready(const needs_you_facts *facts) {
    const posting_view_facts *view;
    if (facts == NULL || facts->view == NULL || facts->access == NULL || facts->room == NULL) return false;
    view = facts->view;
    return view->alerts != NULL && view->posts != NULL && view->pubs != NULL && view->rules != NULL;
}

static bool needs_you_allowed(const needs_you_facts *facts, const call_ticket *ticket, uint8_t tool) {
    return posting_ask_authorize(facts->access, ticket, tool) == POSTING_REASON_OK;
}

static bool needs_you_is_owner_action(const char *name) {
    if (strcmp(name, "rule_set") == 0 || strcmp(name, "switch_set") == 0) return true;
    return strcmp(name, "refresh_auth") == 0 || strcmp(name, "route_ids_set") == 0;
}

static bool needs_you_can_settle(const needs_you_facts *facts, const call_ticket *ticket, const char *name) {
    if (name == NULL) return false;
    if (needs_you_is_owner_action(name)) return posting_setup_is_owner(facts->view->owners, ticket);
    if (strcmp(name, "approve") == 0) return needs_you_allowed(facts, ticket, POSTING_TOOL_APPROVE);
    if (strcmp(name, "resolve") == 0) return needs_you_allowed(facts, ticket, POSTING_TOOL_RESOLVE);
    if (strcmp(name, "clear") == 0) return needs_you_allowed(facts, ticket, POSTING_TOOL_CLEAR);
    if (strcmp(name, "withdraw") == 0) return needs_you_allowed(facts, ticket, POSTING_TOOL_WITHDRAW);
    if (strcmp(name, "schedule") == 0) return needs_you_allowed(facts, ticket, POSTING_TOOL_SCHEDULE);
    return needs_you_allowed(facts, ticket, POSTING_TOOL_EDIT);
}

static int64_t needs_you_now_us(int64_t now_utc) {
    if (now_utc > INT64_MAX / NEEDS_YOU_MICROS) return INT64_MAX;
    if (now_utc < INT64_MIN / NEEDS_YOU_MICROS) return INT64_MIN;
    return now_utc * NEEDS_YOU_MICROS;
}

static int64_t needs_you_draft_utc(const needs_you_facts *facts, const posts_entry *entry) {
    const posting_view_facts *view = facts->view;
    posting_view_plan_facts asked = {.rules = view->rules, .posts = view->posts, .pubs = view->pubs,
                                     .schedule = view->schedule, .week_batch = view->week_batch,
                                     .content = view->content, .room = &facts->room->plan_room,
                                     .now_us = needs_you_now_us(view->now_utc)};
    posting_when_plan plan = posting_view_plan_for(&asked, entry);
    if (plan.kind == POSTING_WHEN_PLAN_NONE || plan.kind == POSTING_WHEN_PLAN_NO_TIME) return 0;
    return plan.has_whole_week != 0 ? plan.whole_week.utc : plan.leaves.utc;
}

static bool needs_you_is_past(int64_t due_utc, int64_t now_utc) {
    return due_utc > 0 && due_utc <= now_utc;
}

static bool needs_you_is_soon(int64_t due_utc, int64_t now_utc) {
    if (due_utc <= 0 || due_utc <= now_utc) return false;
    if (now_utc < 0 && due_utc > INT64_MAX + now_utc) return false;
    return due_utc - now_utc < (int64_t)NEEDS_YOU_SOON_S;
}

static bool needs_you_has_no_yes(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE;
}

static bool needs_you_post_online(const posting_view_facts *view, const posts_entry *entry) {
    return view->follow != NULL && posting_facts_is_online(view, entry->post_id);
}

static uint32_t needs_you_post_slot(const posts_state *posts, const posts_entry *entry) {
    ptrdiff_t offset = entry - posts->entries;
    if (offset < 0 || offset >= POSTS_CAP) return POSTS_CAP;
    return (uint32_t)offset;
}

static void needs_you_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1u;
}

static void needs_you_note_first(needs_you_out *out, const needs_you_hit *hit) {
    if (hit->due_utc <= 0) return;
    if (out->first_utc != 0 && hit->due_utc > out->first_utc) return;
    if (out->first_utc == hit->due_utc) {
        if (hit->is_soon != 0u) out->first_is_soon = 1u;
        return;
    }
    out->first_utc = hit->due_utc;
    out->first_is_soon = hit->is_soon;
    out->first_channel = hit->channel;
    out->first_kind = hit->has_post != 0u ? NEEDS_YOU_FIRST_POST : NEEDS_YOU_FIRST_CHANNEL;
    memset(out->first_post, 0, sizeof out->first_post);
    if (hit->has_post != 0u && hit->post_id != NULL) memcpy(out->first_post, hit->post_id, EDITORIAL_ID_BYTES);
}

static void needs_you_note_flags(const needs_you_facts *facts, const needs_you_hit *hit, needs_you_out *out) {
    uint32_t slot = hit->entry != NULL ? needs_you_post_slot(facts->view->posts, hit->entry) : POSTS_CAP;
    if (slot >= POSTS_CAP) {
        needs_you_bump(&out->total);
        return;
    }
    if ((facts->room->post_flags[slot] & NEEDS_YOU_FLAG_TOTAL) == 0u) {
        facts->room->post_flags[slot] |= NEEDS_YOU_FLAG_TOTAL;
        needs_you_bump(&out->total);
    }
    if (hit->is_missed != 0u && (facts->room->post_flags[slot] & NEEDS_YOU_FLAG_MISSED) == 0u) {
        facts->room->post_flags[slot] |= NEEDS_YOU_FLAG_MISSED;
        needs_you_bump(&out->missed);
    }
    if (hit->is_soon != 0u && (facts->room->post_flags[slot] & NEEDS_YOU_FLAG_SOON) == 0u) {
        facts->room->post_flags[slot] |= NEEDS_YOU_FLAG_SOON;
        needs_you_bump(&out->soon);
    }
}

static void needs_you_record(const needs_you_facts *facts, needs_you_hit *hit, needs_you_out *out) {
    bool online = hit->entry != NULL && needs_you_post_online(facts->view, hit->entry);
    bool past = hit->force_missed != 0u || needs_you_is_past(hit->due_utc, facts->view->now_utc);
    hit->is_missed = (hit->entry != NULL && !online && past) ? 1u : 0u;
    hit->is_soon = (hit->entry != NULL && hit->is_missed == 0u && needs_you_has_no_yes(hit->entry) &&
                    needs_you_is_soon(hit->due_utc, facts->view->now_utc)) ? 1u : 0u;
    needs_you_note_flags(facts, hit, out);
    needs_you_note_first(out, hit);
}

static int64_t needs_you_alert_due(const needs_you_facts *facts, const posting_alert_record *record,
                                   const posts_entry *entry) {
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && entry != NULL) {
        return needs_you_draft_utc(facts, entry);
    }
    return record->due_utc > 0 ? record->due_utc : 0;
}

static void needs_you_visit_alert(const needs_you_facts *facts, const call_ticket *ticket,
                                  const posting_alert_record *record, needs_you_out *out) {
    bool has_post = posting_alerts_has_post(record);
    posting_alert_action action = posting_alerts_action(record->kind, record->reason, has_post);
    needs_you_hit hit = {.channel = record->channel, .has_post = has_post ? 1u : 0u, .post_id = record->post_id};
    if (record->active == 0u || posting_alerts_not_sent(record)) return;
    if (record->severity != POSTING_ALERT_SEVERITY_PERSON) return;
    if (!posting_rows_alert_shown(facts->view, record)) return;
    if (!needs_you_can_settle(facts, ticket, action.name)) return;
    hit.entry = has_post ? posts_find(facts->view->posts, record->post_id) : NULL;
    hit.due_utc = needs_you_alert_due(facts, record, hit.entry);
    hit.force_missed = record->kind == POSTING_ALERT_POST_MISSED ? 1u : 0u;
    needs_you_record(facts, &hit, out);
}

static int64_t needs_you_planned_utc(const posting_view_facts *view, const posts_entry *entry) {
    int64_t due_utc = 0;
    if (view->schedule == NULL) return 0;
    return schedule_due_utc(view->schedule, entry->post_id, &due_utc) ? due_utc : 0;
}

static void needs_you_visit_post(const needs_you_facts *facts, const call_ticket *ticket,
                                 const posts_entry *entry, needs_you_out *out) {
    needs_you_hit hit = {.entry = entry, .channel = entry->channel, .has_post = 1u, .post_id = entry->post_id};
    if (posting_facts_alerts_nowhere(facts->view, entry)) {
        if (!posting_setup_is_owner(facts->view->owners, ticket)) return;
    } else if (posting_facts_alerts_held_back(facts->view, entry)) {
        if (!needs_you_allowed(facts, ticket, POSTING_TOOL_EDIT)) return;
    } else {
        return;
    }
    hit.due_utc = needs_you_planned_utc(facts->view, entry);
    needs_you_record(facts, &hit, out);
}

static bool needs_you_leaving_needs_person(const posting_view_facts *view, const publications_record *rec) {
    change_held_facts held = {.alerts = view->alerts, .follow = view->follow,
                              .channels = view->pubs->channels, .now_utc = view->now_utc};
    change_held_why why = rec->state == EDITORIAL_PUB_LIVE_STATE
                              ? change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_DELETE)
                              : CHANGE_HELD_NOT;
    if (why == CHANGE_HELD_NOT) return false;
    return why != CHANGE_HELD_PAUSED || pub_follow_deletion_hold(view->pubs, view->content, rec) != PUB_FOLLOW_HOLD_NONE;
}

static void needs_you_visit_pub(const needs_you_facts *facts, const call_ticket *ticket,
                                const publications_record *rec, needs_you_out *out) {
    needs_you_hit hit = {.channel = rec->channel, .has_post = 1u, .post_id = rec->post_id};
    if (!posting_facts_is_leaving(facts->view, rec)) return;
    if (!needs_you_leaving_needs_person(facts->view, rec)) return;
    if (!needs_you_allowed(facts, ticket, POSTING_TOOL_RESOLVE)) return;
    hit.entry = posts_find(facts->view->posts, rec->post_id);
    needs_you_record(facts, &hit, out);
}

void needs_you_count(const needs_you_facts *facts, uint32_t person, needs_you_out *out) {
    call_ticket ticket = {.caller = CALL_CALLER_PERSON, .person = person};
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (!needs_you_facts_ready(facts) || !needs_you_allowed(facts, &ticket, POSTING_TOOL_ALERTS)) return;
    memset(facts->room->post_flags, 0, sizeof facts->room->post_flags);
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        out->alert_steps += 1u;
        needs_you_visit_alert(facts, &ticket, &facts->view->alerts->records[slot], out);
    }
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        out->post_steps += 1u;
        needs_you_visit_post(facts, &ticket, &facts->view->posts->entries[slot], out);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        out->pub_steps += 1u;
        needs_you_visit_pub(facts, &ticket, &facts->view->pubs->records[slot], out);
    }
}
