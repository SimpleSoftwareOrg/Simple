#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

bool week_batch_time_utc(int64_t time_us, int64_t *out_utc) {
    int64_t seconds = 0;
    if (out_utc == NULL || time_us == INT64_MIN) {
        return false;
    }
    seconds = time_us / 1000000;
    if (time_us < 0 && (time_us % 1000000) != 0) {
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

bool week_batch_any_enabled(const rules_state *rules, const week_batch_override *override) {
    for (uint8_t channel = 1u; channel <= EDITORIAL_CHANNELS_MAX; channel++) {
        if (week_batch_rule_on(rules, override, channel)) return true;
    }
    return false;
}

uint8_t week_batch_effective_state(const week_batch_override *override, const posts_entry *entry) {
    if (override == NULL || override->has_post == 0u || entry == NULL) {
        return entry != NULL ? entry->state : 0u;
    }
    if (override->revision != entry->revision) {
        return entry->state;
    }
    if (memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) {
        return entry->state;
    }
    return override->post_state;
}

int64_t week_batch_effective_approved_us(const week_batch_override *override, const posts_entry *entry,
                                         int64_t now_us) {
    if (override != NULL && override->has_post != 0u && override->revision == entry->revision &&
        memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0 &&
        override->approved_us != INT64_MIN) {
        return override->approved_us;
    }
    return entry->updated_us != INT64_MIN ? entry->updated_us : now_us;
}

static bool state_counts_active(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool state_counts_approved(uint8_t state) {
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool state_counts_blocking(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE;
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
    uint8_t state = week_batch_effective_state(scan->override, entry);
    if (entry->channel != channel || !state_counts_active(state)) return 0u;
    if (!rules_week_day(scan->rules, entry->event_start_utc, &entry_week)) return 0u;
    if (entry_week != week_day) return 0u;
    return state;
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

static bool entry_pickable(const week_batch_scan_ctx *scan, const posts_entry *entry,
                           bool channel_only, uint8_t channel) {
    uint8_t state = week_batch_effective_state(scan->override, entry);
    if (state != EDITORIAL_POST_APPROVED_STATE && state != EDITORIAL_POST_SCHEDULED_STATE) {
        return false;
    }
    if (channel_only && entry->channel != channel) {
        return false;
    }
    return week_batch_rule_on(scan->rules, scan->override, entry->channel);
}

static bool pick_approved_entry(const week_batch_scan_ctx *scan, bool channel_only, uint8_t channel,
                                week_batch_group *group) {
    const posts_state *posts = scan != NULL ? scan->posts : NULL;
    uint32_t count = posts == NULL ? 0u : (posts->count > POSTS_CAP ? POSTS_CAP : posts->count);
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        int32_t week_day = 0;
        if (!entry_pickable(scan, entry, channel_only, channel)) {
            continue;
        }
        if (!rules_week_day(scan->rules, entry->event_start_utc, &week_day)) {
            continue;
        }
        if (week_batch_group_scan(scan, entry->channel, week_day, group) && group->approved > 0u) {
            return true;
        }
    }
    return false;
}

bool week_batch_find_group(const week_batch_scan_ctx *scan, bool channel_only, uint8_t channel,
                           week_batch_group *group) {
    if (scan == NULL || group == NULL) {
        return false;
    }
    memset(group, 0, sizeof *group);
    if (channel_only && (channel < 1u || channel > EDITORIAL_CHANNELS_MAX)) {
        return false;
    }
    return pick_approved_entry(scan, channel_only, channel, group);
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
    scan = (week_batch_scan_ctx){.posts = query->posts, .rules = query->rules, .override = NULL};
    if (!week_batch_group_scan(&scan, channel, week_day, &group)) {
        return false;
    }
    copy_group_counts(&group, counts);
    return true;
}

static bool post_group_counts(const week_batch_query *query, const posts_entry *entry,
                              int32_t *out_week_day, week_batch_group *group) {
    week_batch_scan_ctx scan = {.posts = query->posts, .rules = query->rules, .override = NULL};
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
    if (entry == NULL || (entry->state != EDITORIAL_POST_APPROVED_STATE &&
                          entry->state != EDITORIAL_POST_SCHEDULED_STATE)) {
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
