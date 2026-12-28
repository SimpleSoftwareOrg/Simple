#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"

static const uint32_t postshadow_held_gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};

static bool postshadow_stale_better(const postshadow_draft_item *cand, const postshadow_draft_item *best) {
    if (cand->entry->revision != best->entry->revision) return cand->entry->revision > best->entry->revision;
    if (cand->entry->updated_seq != best->entry->updated_seq) return cand->entry->updated_seq > best->entry->updated_seq;
    return memcmp(cand->entry->post_id, best->entry->post_id, EDITORIAL_ID_BYTES) < 0;
}

static bool postshadow_stale_valid(const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE) return false;
    if (entry->channel < 1u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    return entry->text_bytes <= EDITORIAL_TEXT_MAX && entry->image_count <= EDITORIAL_IMAGES_MAX;
}

static int32_t postshadow_stale_week(const postshadow_log_view *log_view, const posts_entry *entry) {
    int64_t stamp = 0;
    int32_t week_day = POSTSHADOW_NO_WEEK;
    if (log_view->sched != NULL) {
        int64_t planned_utc = 0;
        if (schedule_due_utc(log_view->sched, entry->post_id, &planned_utc) && planned_utc != 0) stamp = planned_utc;
    }
    if (stamp == 0) stamp = entry->due_utc != 0 ? entry->due_utc : entry->event_start_utc;
    if (stamp == 0) return POSTSHADOW_NO_WEEK;
    if (!postshadow_week_monday_from_utc(log_view->zone, stamp, &week_day)) return POSTSHADOW_NO_WEEK;
    return week_day;
}

static bool postshadow_stale_prepare(const postshadow_log_view *log_view, const postshadow_options *options,
                                     uint32_t slot, postshadow_draft_item *item) {
    const posts_entry *entry = &log_view->posts->entries[slot];
    uint8_t target;
    if (!postshadow_stale_valid(entry)) return false;
    target = postshadow_channel_map_target(&options->channel_map, entry->channel);
    if (target == 0) return false;
    postshadow_fill_draft_item(log_view->posts, log_view->sched, slot, item);
    item->effective_channel = target;
    item->week_day = item->is_weekly != 0 ? postshadow_stale_week(log_view, entry) : POSTSHADOW_NO_WEEK;
    return true;
}

static uint64_t postshadow_stale_event_hash(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES],
                                            const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    uint64_t seed = ((uint64_t)channel << 16) | ((uint64_t)(unsigned char)lang[0] << 8) |
                    (uint64_t)(unsigned char)lang[1];
    return postshadow_mix_hash(postshadow_hash_bytes(postshadow_mix_hash(seed), event_id, EDITORIAL_ID_BYTES));
}

static bool postshadow_stale_event_key_eq(const postshadow_draft_item *left, const postshadow_draft_item *right) {
    if (left->effective_channel != right->effective_channel) return false;
    if (left->entry->lang[0] != right->entry->lang[0] || left->entry->lang[1] != right->entry->lang[1]) return false;
    return memcmp(left->entry->event_id, right->entry->event_id, EDITORIAL_ID_BYTES) == 0;
}

static void postshadow_stale_hash_store(postshadow_work *work, uint32_t item_index) {
    const postshadow_draft_item *item = &work->stale_items[item_index];
    uint64_t mask = (uint64_t)(POSTSHADOW_DRAFT_HASH_SLOTS - 1u);
    uint64_t slot = postshadow_stale_event_hash(item->effective_channel, item->entry->lang, item->entry->event_id) & mask;
    for (uint32_t step = 0; step < POSTSHADOW_DRAFT_HASH_SLOTS; step++) {
        uint32_t stored = work->stale_hash[slot];
        work->match_steps += 1u;
        if (stored == 0) {
            work->stale_hash[slot] = item_index + 1u;
            return;
        }
        if (postshadow_stale_event_key_eq(&work->stale_items[stored - 1u], item)) {
            if (postshadow_stale_better(item, &work->stale_items[stored - 1u])) {
                work->stale_hash[slot] = item_index + 1u;
            }
            return;
        }
        slot = (slot + 1u) & mask;
    }
}

static bool postshadow_stale_pair_eq(const postshadow_draft_item *item, const postshadow_pair *pair) {
    if (item->is_weekly != 0) return false;
    if (item->effective_channel != pair->export_channel) return false;
    if (item->entry->lang[0] != pair->lang[0] || item->entry->lang[1] != pair->lang[1]) return false;
    return memcmp(item->entry->event_id, pair->event_id, EDITORIAL_ID_BYTES) == 0;
}

static bool postshadow_stale_hash_find(postshadow_work *work, const postshadow_pair *pair, uint32_t *out_index) {
    uint64_t mask = (uint64_t)(POSTSHADOW_DRAFT_HASH_SLOTS - 1u);
    uint64_t slot = postshadow_stale_event_hash(pair->export_channel, pair->lang, pair->event_id) & mask;
    for (uint32_t step = 0; step < POSTSHADOW_DRAFT_HASH_SLOTS; step++) {
        uint32_t stored = work->stale_hash[slot];
        work->match_steps += 1u;
        if (stored == 0) return false;
        if (postshadow_stale_pair_eq(&work->stale_items[stored - 1u], pair)) {
            *out_index = stored - 1u;
            return true;
        }
        slot = (slot + 1u) & mask;
    }
    return false;
}

static int postshadow_stale_key_compare(const postshadow_draft_item *item, uint8_t channel,
                                        const char lang[EDITORIAL_LANG_BYTES], int32_t week_day) {
    int cmp_val = 0;
    if (item->effective_channel != channel) return item->effective_channel < channel ? -1 : 1;
    cmp_val = memcmp(item->entry->lang, lang, EDITORIAL_LANG_BYTES);
    if (cmp_val != 0) return cmp_val;
    if (item->week_day != week_day) return item->week_day < week_day ? -1 : 1;
    return 0;
}

static bool postshadow_stale_weekly_before(const postshadow_work *work, uint32_t left_index, uint32_t right_index) {
    const postshadow_draft_item *left = &work->stale_items[left_index];
    const postshadow_draft_item *right = &work->stale_items[right_index];
    int cmp_val = postshadow_stale_key_compare(left, right->effective_channel, right->entry->lang, right->week_day);
    if (cmp_val != 0) return cmp_val < 0;
    return postshadow_stale_better(left, right);
}

static void postshadow_sort_stale_pass(postshadow_work *work, uint32_t gap) {
    for (uint32_t outer = gap; outer < work->stale_weekly_count; outer++) {
        uint32_t saved = work->stale_weekly_order[outer];
        uint32_t inner = outer;
        while (inner >= gap &&
               postshadow_stale_weekly_before(work, saved, work->stale_weekly_order[inner - gap])) {
            work->stale_weekly_order[inner] = work->stale_weekly_order[inner - gap];
            inner -= gap;
        }
        work->stale_weekly_order[inner] = saved;
    }
}

static void postshadow_sort_stale_weekly(postshadow_work *work) {
    size_t gap_total = sizeof postshadow_held_gaps / sizeof postshadow_held_gaps[0];
    for (size_t gap_idx = 0; gap_idx < gap_total; gap_idx++) {
        postshadow_sort_stale_pass(work, postshadow_held_gaps[gap_idx]);
    }
}

static void postshadow_stale_add(postshadow_work *work, const postshadow_draft_item *item) {
    uint32_t index = work->stale_count;
    work->stale_items[index] = *item;
    work->stale_count += 1u;
    if (item->is_weekly != 0) {
        if (item->week_day != POSTSHADOW_NO_WEEK) {
            work->stale_weekly_order[work->stale_weekly_count] = index;
            work->stale_weekly_count += 1u;
        }
        return;
    }
    postshadow_stale_hash_store(work, index);
}

static void postshadow_collect_stale(const postshadow_log_view *log_view, const postshadow_options *options,
                                     postshadow_work *work) {
    memset(work->stale_hash, 0, sizeof work->stale_hash);
    memset(work->stale_used, 0, sizeof work->stale_used);
    work->stale_count = 0;
    work->stale_weekly_count = 0;
    if (log_view->posts == NULL) return;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        postshadow_draft_item item;
        if (!postshadow_stale_prepare(log_view, options, slot, &item)) continue;
        postshadow_stale_add(work, &item);
    }
}

static void postshadow_apply_held(postshadow_work *work, postshadow_pair *pair, uint32_t stale_index) {
    pair->diff_mask = (uint8_t)(pair->diff_mask | POSTSHADOW_DIFF_HELD);
    memcpy(pair->post_id, work->stale_items[stale_index].entry->post_id, EDITORIAL_ID_BYTES);
    work->stale_used[stale_index] = true;
    work->report.held_here += 1u;
}

static void postshadow_name_held_event(postshadow_work *work) {
    for (uint32_t index = 0; index < work->report.pair_count; index++) {
        postshadow_pair *pair = &work->report.pairs[index];
        uint32_t stale_index = 0;
        if (pair->diff_mask != POSTSHADOW_DIFF_MISSING || pair->is_weekly != 0) continue;
        if (!postshadow_stale_hash_find(work, pair, &stale_index)) continue;
        if (work->stale_used[stale_index]) continue;
        postshadow_apply_held(work, pair, stale_index);
    }
}

static uint32_t postshadow_stale_weekly_skip(postshadow_work *work, uint32_t cursor,
                                              const postshadow_export_record *rec, int32_t week_day) {
    while (cursor < work->stale_weekly_count) {
        const postshadow_draft_item *item = &work->stale_items[work->stale_weekly_order[cursor]];
        if (postshadow_stale_key_compare(item, rec->channel, rec->lang, week_day) >= 0) break;
        cursor += 1u;
        work->match_steps += 1u;
    }
    return cursor;
}

static void postshadow_name_held_weekly_at(postshadow_work *work, uint32_t pos, uint32_t *cursor) {
    uint32_t exp_index = work->weekly_order[pos];
    const postshadow_export_record *rec = &work->exported.records[exp_index];
    int32_t week_day = work->export_weeks[exp_index];
    uint32_t mapped = work->report.pair_of_export[exp_index];
    postshadow_pair *pair = mapped == 0 ? NULL : &work->report.pairs[mapped - 1u];
    uint32_t stale_index = 0;
    *cursor = postshadow_stale_weekly_skip(work, *cursor, rec, week_day);
    if (pair == NULL || pair->diff_mask != POSTSHADOW_DIFF_MISSING) return;
    if (*cursor >= work->stale_weekly_count) return;
    stale_index = work->stale_weekly_order[*cursor];
    if (postshadow_stale_key_compare(&work->stale_items[stale_index], rec->channel, rec->lang, week_day) != 0) return;
    if (work->stale_used[stale_index]) return;
    postshadow_apply_held(work, pair, stale_index);
    *cursor += 1u;
    work->match_steps += 1u;
}

static void postshadow_name_held_weekly(const postshadow_scope_range *range, postshadow_work *work) {
    uint32_t cursor = 0;
    for (uint32_t pos = 0; pos < range->weekly_count; pos++) {
        postshadow_name_held_weekly_at(work, pos, &cursor);
    }
}

void postshadow_name_held(const postshadow_log_view *log_view, const postshadow_options *options,
                          const postshadow_scope_range *range, postshadow_work *work) {
    postshadow_collect_stale(log_view, options, work);
    postshadow_sort_stale_weekly(work);
    postshadow_name_held_event(work);
    postshadow_name_held_weekly(range, work);
}
