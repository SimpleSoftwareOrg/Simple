#include <string.h>

#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/editorial/staff_chat/staff_chat.h"

static const int64_t MICROS = 1000000;

typedef struct open_points {
    int64_t first_us;
    uint32_t at_once;
    uint32_t all;
} open_points;

static int64_t opened_at(const notices_state *state, const posting_alert_record *record) {
    for (uint32_t index = 0; index < state->told_count; index++) {
        const editorial_notices_row *row = &state->told[index];
        if (row->kind == record->kind && row->opened_us == record->first_us &&
            memcmp(row->subject, record->subject, EDITORIAL_ID_BYTES) == 0) return record->last_us;
    }
    return record->first_us;
}

static open_points points_of(const notices_facts *facts, bool take_all) {
    open_points points = {0};
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->words.alerts->records[slot];
        notices_class found;
        int64_t opened;
        if (!notices_is_shown(facts, record) || notices_is_told(facts->state, record)) continue;
        found = notices_class_of(facts, record);
        if (found == NOTICES_CLASS_NEVER) continue;
        points.all += 1u;
        if (found != NOTICES_CLASS_AT_ONCE && !take_all) continue;
        opened = opened_at(facts->state, record);
        if (points.at_once == 0u || opened < points.first_us) points.first_us = opened;
        points.at_once += 1u;
    }
    return points;
}

static bool may_send(const notices_facts *facts) {
    int64_t chat = facts->state->settings.chat_id;
    if (facts->state->settings.enabled == 0 || posting_ask_approver_count(facts->access) == 0u) return false;
    return editorial_notices_chat_valid(chat) && staff_chat_meets(&facts->words.content->places, chat) == STAFF_CHAT_FREE;
}

static uint32_t left_until(int64_t end_us, int64_t now_us, uint32_t most_s) {
    int64_t left = (end_us - now_us + MICROS - 1) / MICROS;
    uint32_t seconds = 0u;
    if (end_us > now_us && left <= most_s) memcpy(&seconds, &left, sizeof seconds);
    return seconds;
}

static bool daily_is_due(const notices_facts *facts, const notices_moment *now) {
    const notices_state *state = facts->state;
    if (now->minute < state->settings.daily_min) return false;
    if (state->last_daily_us == 0 || state->last_daily_us > facts->now_us) return true;
    return now->local_day > state->last_daily_day && facts->now_us - state->last_daily_us >= NOTICES_DAILY_GAP_S * MICROS;
}

static uint32_t urgent_wait(const notices_facts *facts, const notices_moment *now, const open_points *points) {
    const notices_state *state = facts->state;
    uint32_t gather = left_until(points->first_us + NOTICES_GATHER_S * MICROS, facts->now_us, NOTICES_GATHER_S);
    uint32_t gap = state->last_us == 0 ? 0u : left_until(state->last_us + NOTICES_GAP_S * MICROS, facts->now_us, NOTICES_GAP_S);
    if (state->last_day == now->local_day && state->today >= NOTICES_PER_DAY_MAX) {
        return notices_until(now, state->settings.daily_min);
    }
    return gather > gap ? gather : gap;
}

static notices_plan plan_for(const notices_facts *facts, const notices_moment *now, const open_points *points, bool take_all) {
    notices_plan plan = {.wait_s = notices_until(now, facts->state->settings.daily_min)};
    bool is_daily = take_all || daily_is_due(facts, now);
    if (!is_daily && points->at_once == 0u) return plan;
    plan.is_daily = is_daily ? 1u : 0u;
    plan.wait_s = is_daily && !take_all ? 0u : urgent_wait(facts, now, points);
    plan.is_due = plan.wait_s == 0u ? 1u : 0u;
    return plan;
}

static uint32_t held_for(const notices_facts *facts, const notices_moment *now) {
    const notices_state *state = facts->state;
    if (notices_in_flight(state, facts->now_us)) {
        return left_until(state->last_us + NOTICES_FLIGHT_S * MICROS, facts->now_us, NOTICES_FLIGHT_S);
    }
    if (state->last_is_first != 0u) return left_until(state->last_us + NOTICES_GAP_S * MICROS, facts->now_us, NOTICES_GAP_S);
    if (state->hold_us == 0) return 0u;
    if (state->tries >= NOTICES_TRIES_MAX && state->last_day == now->local_day) {
        return notices_until(now, state->settings.daily_min);
    }
    return left_until(state->hold_us + NOTICES_RETRY_S * MICROS, facts->now_us, NOTICES_RETRY_S);
}

static notices_plan first_plan(const notices_facts *facts, const notices_moment *now) {
    const notices_state *state = facts->state;
    if (state->is_waiting != 0u) return (notices_plan){0};
    if (now->is_quiet != 0) return (notices_plan){.wait_s = notices_until(now, state->settings.quiet_to_min)};
    if (state->hold_us != 0) {
        const uint32_t left_s = left_until(state->hold_us + NOTICES_RETRY_S * MICROS, facts->now_us, NOTICES_RETRY_S);
        if (left_s > 0u) return (notices_plan){.wait_s = left_s};
    }
    return (notices_plan){.is_due = 1u, .is_first = 1u};
}

notices_plan notices_plan_of(const notices_facts *facts) {
    notices_moment now = notices_now(facts);
    bool take_all = facts->state->switched_on_at == facts->state->number + 1u;
    open_points points;
    uint32_t held;
    if (!may_send(facts) || now.is_known == 0) return (notices_plan){0};
    if (facts->state->is_started == 0u) return first_plan(facts, &now);
    held = held_for(facts, &now);
    if (held > 0u) return (notices_plan){.wait_s = held};
    points = points_of(facts, take_all);
    if (points.all > 0u && now.is_quiet != 0) {
        return (notices_plan){.wait_s = notices_until(&now, facts->state->settings.quiet_to_min)};
    }
    if (points.all == 0u && notices_unsure(facts->state, facts->now_us) == 0u) {
        return (notices_plan){.wait_s = notices_until(&now, facts->state->settings.daily_min)};
    }
    return plan_for(facts, &now, &points, take_all && points.all > 0u);
}
