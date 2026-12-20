#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

typedef struct rules_day_check {
    int64_t due_utc;
    int32_t local_day;
    uint8_t reason;
    uint8_t time_kind;
    uint8_t stop_search;
    uint8_t reserved;
} rules_day_check;

static void clear_answer(rules_schedule_answer *answer) {
    memset(answer, 0, sizeof *answer);
}

static void refuse_answer(rules_schedule_answer *answer, uint8_t reason) {
    clear_answer(answer);
    answer->reason = reason;
}

static bool day_is_quiet(const rules_state *state, const rules_cadence_set *cadence, int32_t local_day) {
    uint8_t weekday = rules_weekday(local_day);
    if (((cadence->quiet_weekdays >> weekday) & 1u) != 0) {
        return true;
    }
    return rules_quiet_date_has(state, local_day);
}

static bool same_event_other_channel(const rules_slot_record *rec, const rules_cadence_set *cadence,
                                     const uint8_t event_id[RULES_ID_BYTES]) {
    if (rec->used != 1u || rec->channel == cadence->channel) {
        return false;
    }
    return memcmp(rec->event_id, event_id, RULES_ID_BYTES) == 0;
}

static bool earlier_required_utc(const rules_state *state, const rules_cadence_set *cadence,
                                 const rules_slot_record *rec, int64_t *out_req) {
    const rules_cadence_set *other = rules_channel_of(state, rec->channel);
    if (other == NULL || other->order_rank == 0 || other->order_rank >= cadence->order_rank) {
        return false;
    }
    if (!rules_add_i64_checked(rec->due_utc, (int64_t)cadence->min_gap_s, out_req)) {
        *out_req = INT64_MAX;
    }
    return true;
}

static bool order_bounds(const rules_state *state, const rules_cadence_set *cadence,
                         const uint8_t event_id[RULES_ID_BYTES], int64_t *min_utc) {
    bool has_min = false;
    if (cadence->order_rank == 0) {
        return false;
    }
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *rec = &state->scheduled[index];
        int64_t required = 0;
        if (!same_event_other_channel(rec, cadence, event_id)) {
            continue;
        }
        if (earlier_required_utc(state, cadence, rec, &required) && (!has_min || required > *min_utc)) {
            *min_utc = required;
            has_min = true;
        }
    }
    return has_min;
}

static bool later_channel_conflicts(const rules_state *state, const rules_cadence_set *cadence,
                                    const uint8_t event_id[RULES_ID_BYTES], int64_t due_utc) {
    if (cadence->order_rank == 0) {
        return false;
    }
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *rec = &state->scheduled[index];
        const rules_cadence_set *other = NULL;
        int64_t earliest = 0;
        if (!same_event_other_channel(rec, cadence, event_id)) {
            continue;
        }
        other = rules_channel_of(state, rec->channel);
        if (other != NULL && other->order_rank > cadence->order_rank &&
            (!rules_add_i64_checked(due_utc, (int64_t)other->min_gap_s, &earliest) || earliest > rec->due_utc)) {
            return true;
        }
    }
    return false;
}

static bool preferred_utc(const rules_zone_set *zone, const rules_cadence_set *cadence, int32_t local_day,
                          rules_utc_match *match) {
    rules_local_time local;
    int32_t year = 0;
    memset(&local, 0, sizeof local);
    if (!rules_ymd_from_day(local_day, &year, &local.month, &local.day)) {
        return false;
    }
    local.year = rules_to_u16(year);
    local.hour = cadence->pref_hour;
    local.minute = cadence->pref_minute;
    return rules_local_to_utc(zone, &local, match) != RULES_TIME_INVALID;
}

static uint8_t check_day_policy(const rules_state *state, const rules_cadence_set *cadence, int32_t local_day) {
    if (day_is_quiet(state, cadence, local_day)) {
        return RULES_REFUSE_QUIET_DAY;
    }
    if (cadence->max_per_day == 0 ||
        rules_day_post_count(state, cadence->channel, local_day) >= cadence->max_per_day) {
        return RULES_REFUSE_CADENCE_LIMIT;
    }
    return RULES_OK;
}

static uint8_t check_day_slot(const rules_state *state, const rules_cadence_set *cadence,
                              const rules_post_req *request, rules_day_check *check) {
    rules_utc_match match;
    if (!preferred_utc(&state->zone, cadence, check->local_day, &match)) {
        check->stop_search = 1u;
        return RULES_REFUSE_TOO_LATE;
    }
    check->due_utc = match.utc;
    check->time_kind = match.kind;
    if (check->due_utc > request->event_start_utc) {
        return RULES_REFUSE_TOO_LATE;
    }
    if (check->due_utc < request->approved_utc) {
        check->stop_search = 1u;
        return RULES_REFUSE_TOO_LATE;
    }
    return check_day_policy(state, cadence, check->local_day);
}

static uint8_t apply_order_constraints(const rules_state *state, const rules_cadence_set *cadence,
                                       const rules_post_req *request, rules_day_check *check) {
    int64_t min_utc = 0;
    if (order_bounds(state, cadence, request->event_id, &min_utc) && check->due_utc < min_utc) {
        int32_t shifted_day = rules_local_day(&state->zone, min_utc);
        uint8_t policy = check_day_policy(state, cadence, shifted_day);
        if (min_utc > request->event_start_utc) {
            return RULES_REFUSE_TOO_LATE;
        }
        if (policy != RULES_OK) {
            return policy;
        }
        check->due_utc = min_utc;
        check->local_day = shifted_day;
    }
    return later_channel_conflicts(state, cadence, request->event_id, check->due_utc)
               ? RULES_REFUSE_CHANNEL_ORDER
               : RULES_OK;
}

static uint8_t validate_schedule_inputs(const rules_state *state, const rules_post_req *request,
                                        const rules_cadence_set **out_cadence) {
    if (state->zone_set != 1u || !rules_zone_valid(&state->zone)) {
        return RULES_REFUSE_NO_ZONE;
    }
    if (!rules_all_zero(request->reserved, sizeof request->reserved)) {
        return RULES_REFUSE_BAD_RULE;
    }
    *out_cadence = rules_channel_of(state, request->channel);
    if (*out_cadence == NULL) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    return request->approved_utc > request->event_start_utc ? RULES_REFUSE_TOO_LATE : RULES_OK;
}

static int32_t compute_target_day(const rules_zone_set *zone, const rules_cadence_set *cadence,
                                  const rules_post_req *request) {
    int64_t target_utc = request->approved_utc;
    if (cadence->lead_s > 0 && !rules_sub_i64_checked(request->event_start_utc, (int64_t)cadence->lead_s, &target_utc)) {
        target_utc = request->approved_utc;
    }
    if (target_utc < request->approved_utc) {
        target_utc = request->approved_utc;
    }
    return rules_local_day(zone, target_utc);
}

static uint8_t try_day(const rules_state *state, const rules_cadence_set *cadence,
                       const rules_post_req *request, rules_day_check *check) {
    uint8_t reason = check_day_slot(state, cadence, request, check);
    if (reason != RULES_OK) {
        return reason;
    }
    return apply_order_constraints(state, cadence, request, check);
}

static void accept_day(rules_schedule_answer *answer, const rules_day_check *check) {
    answer->due_utc = check->due_utc;
    answer->local_day = check->local_day;
    answer->allowed = 1u;
    answer->time_kind = check->time_kind;
}

static void search_earlier_day(const rules_state *state, const rules_cadence_set *cadence,
                               const rules_post_req *request, rules_schedule_answer *answer) {
    int32_t approved_day = rules_local_day(&state->zone, request->approved_utc);
    int32_t candidate = compute_target_day(&state->zone, cadence, request);
    uint8_t first_reason = RULES_OK;
    for (uint32_t step = 0; step < RULES_DAYS_SEARCH_MAX && candidate >= approved_day; step++) {
        rules_day_check check = {.local_day = candidate};
        uint8_t reason = try_day(state, cadence, request, &check);
        if (reason == RULES_OK) {
            accept_day(answer, &check);
            return;
        }
        first_reason = first_reason == RULES_OK ? reason : first_reason;
        if (check.stop_search == 1u || candidate == RULES_FIRST_DAY) {
            break;
        }
        candidate -= 1;
    }
    refuse_answer(answer, first_reason == RULES_OK ? RULES_REFUSE_TOO_LATE : first_reason);
}

void rules_schedule_post(const rules_state *state, const rules_post_req *request, rules_schedule_answer *answer) {
    const rules_cadence_set *cadence = NULL;
    uint8_t problem = 0;
    if (answer == NULL) {
        return;
    }
    clear_answer(answer);
    if (state == NULL || request == NULL) {
        refuse_answer(answer, RULES_REFUSE_BAD_INPUT);
        return;
    }
    problem = validate_schedule_inputs(state, request, &cadence);
    if (problem != RULES_OK) {
        refuse_answer(answer, problem);
        return;
    }
    search_earlier_day(state, cadence, request, answer);
}
