#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

bool week_batch_time_utc(int64_t time_us, int64_t *out_utc) {
    int64_t seconds = 0;
    if (out_utc == NULL || time_us == INT64_MIN) {
        return false;
    }
    seconds = time_us / CORE_MICROS_PER_SECOND;
    if (time_us < 0 && (time_us % CORE_MICROS_PER_SECOND) != 0) {
        seconds -= 1;
    }
    *out_utc = seconds;
    return true;
}

bool week_batch_rule_on(const rules_state *rules, const week_batch_override *override, uint8_t channel) {
    if (override != NULL && override->has_rule != 0u && override->rule_channel == channel) {
        return override->rule_enabled != 0u;
    }
    return rules_week_batch_enabled(rules, channel);
}

static bool state_counts_blocking(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE;
}

static bool in_whole_week(const week_batch_override *override, const posts_entry *entry) {
    int32_t week_day = 0;
    return override->is_whole_week != 0u && entry->channel == override->whole_channel &&
           rules_week_day(override->whole_rules, entry->event_start_utc, &week_day) && week_day == override->whole_week_day;
}

static bool approved_with(const week_batch_override *override, const posts_entry *entry) {
    if (state_counts_blocking(entry->state) && in_whole_week(override, entry)) {
        return true;
    }
    for (uint32_t index = 0u; index < override->approved_count; index++) {
        if (memcmp(override->approved_ids[index], entry->post_id, EDITORIAL_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static uint8_t state_with(const week_batch_override *override, const posts_entry *entry) {
    if (override == NULL) {
        return entry->state;
    }
    if (state_counts_blocking(entry->state) && approved_with(override, entry)) {
        return EDITORIAL_POST_APPROVED_STATE;
    }
    if (override->has_post == 0u) {
        return entry->state;
    }
    if (override->revision != entry->revision) {
        return entry->state;
    }
    if (memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) {
        return entry->state;
    }
    return override->post_state;
}

static bool state_counts_active(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

uint8_t week_batch_effective_state(const week_batch_scan_ctx *scan, const posts_entry *entry) {
    uint8_t state = state_with(scan->override, entry);
    uint32_t near_slot = 0;
    if (state == EDITORIAL_POST_SCHEDULED_STATE || !state_counts_active(state)) {
        return state;
    }
    if (scan->posts != NULL && entry >= scan->posts->entries) {
        near_slot = core_at_most_u32((uint64_t)(entry - scan->posts->entries) % POSTS_CAP, POSTS_CAP - 1u);
    }
    return posting_out_is_held_back(scan->content, entry->post_id, near_slot) ? EDITORIAL_POST_SCHEDULED_STATE : state;
}

int64_t week_batch_effective_approved_us(const week_batch_override *override, const posts_entry *entry,
                                         int64_t now_us) {
    if (override != NULL && approved_with(override, entry)) {
        return override->approved_us;
    }
    if (override != NULL && override->has_post != 0u && override->revision == entry->revision &&
        memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0 &&
        override->approved_us != INT64_MIN) {
        return override->approved_us;
    }
    return entry->updated_us != INT64_MIN ? entry->updated_us : now_us;
}

static bool state_counts_approved(uint8_t state) {
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void group_consider(week_batch_group *group, uint8_t state, int64_t event_start) {
    group->total += 1u;
    if (!group->has_any || event_start < group->earliest_start) {
        group->earliest_start = event_start;
        group->has_any = 1u;
    }
    if (state_counts_approved(state)) {
        group->approved += 1u;
    }
    if (state_counts_blocking(state)) {
        group->blocking += 1u;
    }
}

static uint8_t entry_week_state(const week_batch_scan_ctx *scan, const posts_entry *entry,
                                uint8_t channel, int32_t week_day) {
    int32_t entry_week = 0;
    uint8_t state;
    if (entry->channel != channel || !rules_week_day(scan->rules, entry->event_start_utc, &entry_week)) return 0u;
    if (entry_week != week_day) return 0u;
    state = week_batch_effective_state(scan, entry);
    return state_counts_active(state) ? state : 0u;
}

bool week_batch_group_scan(const week_batch_scan_ctx *scan, uint8_t channel, int32_t week_day,
                           week_batch_group *group) {
    const posts_state *posts = scan != NULL ? scan->posts : NULL;
    uint32_t count = 0u;
    if (posts == NULL || scan->rules == NULL || group == NULL || channel < 1u ||
        channel > EDITORIAL_CHANNELS_MAX) {
        return false;
    }
    *group = (week_batch_group){.channel = channel, .week_day = week_day};
    count = posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        uint8_t state = entry_week_state(scan, entry, channel, week_day);
        if (state == 0u) {
            continue;
        }
        group_consider(group, state, entry->event_start_utc);
    }
    return true;
}

bool week_batch_entry_group(const week_batch_scan_ctx *scan, const posts_entry *entry, week_batch_group *group) {
    int32_t week_day = 0;
    if (!week_batch_rule_on(scan->rules, scan->override, entry->channel)) {
        return false;
    }
    return rules_week_day(scan->rules, entry->event_start_utc, &week_day) &&
           week_batch_group_scan(scan, entry->channel, week_day, group);
}

bool week_batch_in_group(const week_batch_scan_ctx *scan, const week_batch_group *group, const posts_entry *entry) {
    return entry_week_state(scan, entry, group->channel, group->week_day) == EDITORIAL_POST_APPROVED_STATE;
}

static void copy_group_counts(const week_batch_group *group, week_batch_counts *target) {
    target->approved = group->approved;
    target->total = group->total;
    target->blocking = group->blocking;
}

bool week_batch_group_counts(const week_batch_query *query, uint8_t channel, int32_t week_day,
                             week_batch_counts *counts) {
    week_batch_scan_ctx scan;
    week_batch_group group;
    if (query == NULL || counts == NULL) {
        return false;
    }
    memset(counts, 0, sizeof *counts);
    scan = (week_batch_scan_ctx){.posts = query->posts, .rules = query->rules, .content = query->content};
    if (!week_batch_group_scan(&scan, channel, week_day, &group)) {
        return false;
    }
    copy_group_counts(&group, counts);
    return true;
}

static bool post_group_counts(const week_batch_query *query, const posts_entry *entry,
                              int32_t *out_week_day, week_batch_group *group) {
    week_batch_scan_ctx scan = {.posts = query->posts, .rules = query->rules, .content = query->content};
    if (week_batch_effective_state(&scan, entry) != EDITORIAL_POST_APPROVED_STATE) {
        return false;
    }
    if (!rules_week_day(query->rules, entry->event_start_utc, out_week_day)) {
        return false;
    }
    return week_batch_group_scan(&scan, entry->channel, *out_week_day, group);
}

static bool post_entry_held(const week_batch_query *query, const posts_entry *entry, week_batch_counts *counts) {
    week_batch_group group;
    int32_t week_day = 0;
    if (query->batch == NULL || !week_batch_rule_on(query->rules, NULL, entry->channel)) {
        return false;
    }
    if (!post_group_counts(query, entry, &week_day, &group)) {
        return false;
    }
    copy_group_counts(&group, counts);
    if (group.blocking == 0u || week_batch_is_released(query->batch, entry->channel, week_day)) {
        return false;
    }
    return true;
}

bool week_batch_post_held(const week_batch_query *query, week_batch_counts *counts_out) {
    const posts_entry *entry = NULL;
    week_batch_counts counts = {0};
    if (query == NULL || counts_out == NULL || query->posts == NULL || query->rules == NULL ||
        query->post_id == NULL) {
        return false;
    }
    entry = posts_find(query->posts, query->post_id);
    if (entry == NULL || entry->state != EDITORIAL_POST_APPROVED_STATE) {
        *counts_out = counts;
        return false;
    }
    if (!post_entry_held(query, entry, &counts)) {
        *counts_out = counts;
        return false;
    }
    *counts_out = counts;
    return true;
}

static const posts_entry *first_missing(const week_batch_scan_ctx *scan, const posts_entry *held, int32_t week_day) {
    const uint32_t count = scan->posts->count > POSTS_CAP ? POSTS_CAP : scan->posts->count;
    const posts_entry *first = NULL;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &scan->posts->entries[index];
        if (!state_counts_blocking(entry_week_state(scan, entry, held->channel, week_day))) continue;
        if (first == NULL || entry->event_start_utc < first->event_start_utc) first = entry;
    }
    return first;
}

const posts_entry *week_batch_missing_beside(const week_batch_query *query) {
    week_batch_counts counts;
    week_batch_scan_ctx scan;
    const posts_entry *held = NULL;
    int32_t week_day = 0;
    if (!week_batch_post_held(query, &counts)) return NULL;
    held = posts_find(query->posts, query->post_id);
    if (held == NULL || !rules_week_day(query->rules, held->event_start_utc, &week_day)) return NULL;
    scan = (week_batch_scan_ctx){.posts = query->posts, .rules = query->rules, .content = query->content};
    return first_missing(&scan, held, week_day);
}
