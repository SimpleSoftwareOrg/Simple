#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"

typedef struct postshadow_week_cursor {
    uint32_t planned_count;
    uint32_t planned_pos;
    uint32_t unplanned_count;
    uint32_t unplanned_pos;
} postshadow_week_cursor;

typedef struct postshadow_match_state {
    uint32_t right_head;
    uint32_t right_end;
    uint32_t left_len;
} postshadow_match_state;

typedef struct postshadow_span {
    uint32_t start;
    uint32_t end;
} postshadow_span;

static const uint32_t postshadow_shell_gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};

static uint64_t postshadow_draft_key_hash(const postshadow_draft_item *item) {
    const posts_entry *entry = item->entry;
    uint64_t seed = ((uint64_t)item->is_weekly << 24) | ((uint64_t)item->effective_channel << 16) |
                    ((uint64_t)(unsigned char)entry->lang[0] << 8) | (uint64_t)(unsigned char)entry->lang[1];
    uint64_t hash = postshadow_mix_hash(seed);
    if (item->is_weekly != 0) {
        return postshadow_mix_hash(postshadow_hash_bytes(hash, entry->post_id, EDITORIAL_ID_BYTES));
    }
    return postshadow_mix_hash(postshadow_hash_bytes(hash, entry->event_id, EDITORIAL_ID_BYTES));
}

static bool postshadow_draft_key_eq(const postshadow_draft_item *left, const postshadow_draft_item *right) {
    if (left->is_weekly != right->is_weekly) return false;
    if (left->is_weekly != 0) {
        return memcmp(left->entry->post_id, right->entry->post_id, EDITORIAL_ID_BYTES) == 0;
    }
    if (left->effective_channel != right->effective_channel) return false;
    if (left->entry->lang[0] != right->entry->lang[0] || left->entry->lang[1] != right->entry->lang[1]) return false;
    return memcmp(left->entry->event_id, right->entry->event_id, EDITORIAL_ID_BYTES) == 0;
}

static void postshadow_insert_draft_at(postshadow_work *work, uint64_t slot, const postshadow_draft_item *item) {
    if (work->draft_count >= POSTS_CAP) return;
    work->drafts[work->draft_count] = *item;
    work->draft_hash[slot] = work->draft_count + 1u;
    work->draft_count += 1u;
}

static void postshadow_hash_store_draft(postshadow_work *work, const postshadow_draft_item *item) {
    uint64_t mask = (uint64_t)(POSTSHADOW_DRAFT_HASH_SLOTS - 1u);
    uint64_t slot = postshadow_draft_key_hash(item) & mask;
    for (uint32_t step = 0; step < POSTSHADOW_DRAFT_HASH_SLOTS; step++) {
        uint32_t stored = work->draft_hash[slot];
        work->match_steps += 1u;
        if (stored == 0) {
            postshadow_insert_draft_at(work, slot, item);
            return;
        }
        if (postshadow_draft_key_eq(&work->drafts[stored - 1u], item)) {
            if (postshadow_draft_is_newer(item->entry, item->slot, &work->drafts[stored - 1u])) {
                work->drafts[stored - 1u] = *item;
            }
            return;
        }
        slot = (slot + 1u) & mask;
    }
}

static bool postshadow_event_draft_matches(const postshadow_draft_item *cand, const postshadow_export_record *exp) {
    if (cand->is_weekly != 0 || cand->effective_channel != exp->channel) return false;
    if (cand->entry->lang[0] != exp->lang[0] || cand->entry->lang[1] != exp->lang[1]) return false;
    return memcmp(cand->entry->event_id, exp->event_id, EDITORIAL_ID_BYTES) == 0;
}

static int32_t postshadow_hash_find_event(postshadow_work *work, const postshadow_export_record *exp) {
    uint64_t seed = ((uint64_t)exp->channel << 16) | ((uint64_t)(unsigned char)exp->lang[0] << 8) |
                    (uint64_t)(unsigned char)exp->lang[1];
    uint64_t mask = (uint64_t)(POSTSHADOW_DRAFT_HASH_SLOTS - 1u);
    uint64_t base = postshadow_hash_bytes(postshadow_mix_hash(seed), exp->event_id, EDITORIAL_ID_BYTES);
    uint64_t slot = postshadow_mix_hash(base) & mask;
    for (uint32_t step = 0; step < POSTSHADOW_DRAFT_HASH_SLOTS; step++) {
        uint32_t stored = work->draft_hash[slot];
        work->match_steps += 1u;
        if (stored == 0) return -1;
        if (postshadow_event_draft_matches(&work->drafts[stored - 1u], exp)) return (int32_t)(stored - 1u);
        slot = (slot + 1u) & mask;
    }
    return -1;
}

static bool postshadow_draft_bounds_ok(const posts_entry *entry) {
    if (!postshadow_is_active_state(entry->state)) return false;
    if (entry->channel < 1u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    return entry->text_bytes <= EDITORIAL_TEXT_MAX && entry->image_count <= EDITORIAL_IMAGES_MAX;
}

static void postshadow_set_draft_week(const postshadow_log_view *log_view, postshadow_draft_item *item) {
    const int64_t planned_utc = item->has_due != 0 ? item->due_utc : item->entry->event_start_utc;
    item->week_day = POSTSHADOW_NO_WEEK;
    if (item->is_weekly != 0 && item->has_due == 0) return;
    if (!postshadow_week_monday_from_utc(log_view->zone, planned_utc, &item->week_day)) item->week_day = POSTSHADOW_NO_WEEK;
}

static bool postshadow_prepare_draft(const postshadow_log_view *log_view, uint32_t slot,
                                     const postshadow_options *options, postshadow_draft_item *item) {
    const posts_entry *entry = &log_view->posts->entries[slot];
    uint8_t target;
    if (!postshadow_draft_bounds_ok(entry)) return false;
    target = postshadow_channel_map_target(&options->channel_map, entry->channel);
    if (target == 0) return false;
    postshadow_fill_draft_item(log_view->posts, log_view->sched, slot, item);
    item->effective_channel = target;
    postshadow_set_draft_week(log_view, item);
    return true;
}

static void postshadow_collect_drafts_view(const postshadow_log_view *log_view, const postshadow_options *options,
                                           postshadow_work *work) {
    work->draft_count = 0;
    if (log_view->posts == NULL) return;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        postshadow_draft_item item;
        if (!postshadow_prepare_draft(log_view, slot, options, &item)) continue;
        postshadow_hash_store_draft(work, &item);
    }
}

static void postshadow_update_range(postshadow_scope_range *range, int64_t stamp, int32_t week_day) {
    if (range->total_count == 0) {
        range->min_utc = stamp;
        range->max_utc = stamp;
        range->min_week = week_day;
        range->max_week = week_day;
    } else {
        if (stamp < range->min_utc) range->min_utc = stamp;
        if (stamp > range->max_utc) range->max_utc = stamp;
        if (week_day < range->min_week) range->min_week = week_day;
        if (week_day > range->max_week) range->max_week = week_day;
    }
    range->total_count += 1u;
}

static void postshadow_open_range(const postshadow_options *options, postshadow_scope_range *range) {
    memset(range, 0, sizeof *range);
    if (!options->has_filter_week) return;
    range->is_one_week = 1u;
    range->min_week = options->filter_week_day;
    range->max_week = options->filter_week_day;
}

static void postshadow_build_scope(const postshadow_log_view *log_view, const postshadow_options *options,
                                   postshadow_work *work, postshadow_scope_range *range) {
    postshadow_open_range(options, range);
    for (uint32_t index = 0; index < work->exported.count; index++) {
        const postshadow_export_record *rec = &work->exported.records[index];
        int32_t week_day = 0;
        if (!postshadow_week_monday_from_utc(log_view->zone, rec->published_utc, &week_day)) continue;
        work->export_weeks[index] = week_day;
        if (options->has_filter_week && week_day != options->filter_week_day) continue;
        postshadow_update_range(range, rec->published_utc, week_day);
        if (rec->is_weekly != 0) {
            work->weekly_order[range->weekly_count] = index;
            range->weekly_count += 1u;
        } else {
            work->event_order[range->event_count] = index;
            range->event_count += 1u;
        }
    }
}

static void postshadow_fill_pair_from_exp(const postshadow_export_record *exp, uint32_t exp_index,
                                          const postshadow_channel_map *map, postshadow_pair *pair) {
    memset(pair, 0, sizeof *pair);
    memcpy(pair->event_id, exp->event_id, EDITORIAL_ID_BYTES);
    pair->ref_utc = exp->published_utc;
    pair->export_index = exp_index;
    pair->export_channel = exp->channel;
    pair->channel = postshadow_channel_map_display(map, exp->channel);
    pair->lang[0] = exp->lang[0];
    pair->lang[1] = exp->lang[1];
    pair->has_export = 1u;
    pair->is_weekly = exp->is_weekly;
}

static void postshadow_emit_export_match(uint32_t exp_index, int32_t draft_idx,
                                         const postshadow_options *options, postshadow_work *work) {
    const postshadow_export_record *exp = &work->exported.records[exp_index];
    postshadow_pair pair;
    postshadow_fill_pair_from_exp(exp, exp_index, &options->channel_map, &pair);
    if (draft_idx < 0) {
        pair.diff_mask = POSTSHADOW_DIFF_MISSING;
    } else {
        uint32_t slot = (uint32_t)draft_idx;
        postshadow_draft_item *draft = &work->drafts[slot];
        postshadow_diff_outcome outcome = postshadow_diff_matched_pair(draft, exp_index, options, work);
        work->matched_drafts[slot] = true;
        if (draft->entry->state != EDITORIAL_POST_SCHEDULED_STATE) work->report.not_planned += 1u;
        memcpy(pair.post_id, draft->entry->post_id, EDITORIAL_ID_BYTES);
        pair.channel = draft->entry->channel;
        pair.draft_slot = draft->slot;
        pair.has_draft = 1u;
        pair.diff_mask = outcome.mask;
        pair.text_offset = outcome.text_offset;
    }
    postshadow_record_pair_result(&work->report, &pair);
}

static bool postshadow_draft_planned_before(const postshadow_draft_item *left, const postshadow_draft_item *right) {
    int lang_cmp;
    if (left->effective_channel != right->effective_channel) {
        return left->effective_channel < right->effective_channel;
    }
    lang_cmp = memcmp(left->entry->lang, right->entry->lang, EDITORIAL_LANG_BYTES);
    if (lang_cmp != 0) return lang_cmp < 0;
    if (left->week_day != right->week_day) return left->week_day < right->week_day;
    if (left->due_utc != right->due_utc) return left->due_utc < right->due_utc;
    return memcmp(left->entry->post_id, right->entry->post_id, EDITORIAL_ID_BYTES) < 0;
}

static bool postshadow_draft_unplanned_before(const postshadow_draft_item *left, const postshadow_draft_item *right) {
    int lang_cmp;
    if (left->effective_channel != right->effective_channel) {
        return left->effective_channel < right->effective_channel;
    }
    lang_cmp = memcmp(left->entry->lang, right->entry->lang, EDITORIAL_LANG_BYTES);
    if (lang_cmp != 0) return lang_cmp < 0;
    return memcmp(left->entry->post_id, right->entry->post_id, EDITORIAL_ID_BYTES) < 0;
}

static bool postshadow_export_weekly_before(const postshadow_work *work, uint32_t left_idx, uint32_t right_idx) {
    const postshadow_export_record *left = &work->exported.records[left_idx];
    const postshadow_export_record *right = &work->exported.records[right_idx];
    int lang_cmp;
    if (left->channel != right->channel) return left->channel < right->channel;
    lang_cmp = memcmp(left->lang, right->lang, EDITORIAL_LANG_BYTES);
    if (lang_cmp != 0) return lang_cmp < 0;
    if (work->export_weeks[left_idx] != work->export_weeks[right_idx]) {
        return work->export_weeks[left_idx] < work->export_weeks[right_idx];
    }
    return left->published_utc < right->published_utc;
}

typedef struct postshadow_sort_list {
    uint32_t *indices;
    uint32_t count;
    bool planned;
    uint8_t reserved[3];
} postshadow_sort_list;

static bool postshadow_draft_index_before(const postshadow_work *work, uint32_t left_idx, uint32_t right_idx,
                                          bool planned) {
    if (planned) return postshadow_draft_planned_before(&work->drafts[left_idx], &work->drafts[right_idx]);
    return postshadow_draft_unplanned_before(&work->drafts[left_idx], &work->drafts[right_idx]);
}

static void postshadow_sort_draft_pass(const postshadow_work *work, const postshadow_sort_list *list, uint32_t gap) {
    for (uint32_t outer = gap; outer < list->count; outer++) {
        uint32_t saved = list->indices[outer];
        uint32_t inner = outer;
        while (inner >= gap && postshadow_draft_index_before(work, saved, list->indices[inner - gap], list->planned)) {
            list->indices[inner] = list->indices[inner - gap];
            inner -= gap;
        }
        list->indices[inner] = saved;
    }
}

static void postshadow_sort_draft_indices(const postshadow_work *work, uint32_t *indices, uint32_t count,
                                          bool planned) {
    postshadow_sort_list list = {indices, count, planned, {0, 0, 0}};
    size_t gap_total = sizeof postshadow_shell_gaps / sizeof postshadow_shell_gaps[0];
    for (size_t gap_idx = 0; gap_idx < gap_total; gap_idx++) {
        postshadow_sort_draft_pass(work, &list, postshadow_shell_gaps[gap_idx]);
    }
}

static void postshadow_sort_weekly_exports(postshadow_work *work, uint32_t count) {
    for (size_t gap_idx = 0; gap_idx < sizeof postshadow_shell_gaps / sizeof postshadow_shell_gaps[0]; gap_idx++) {
        uint32_t gap = postshadow_shell_gaps[gap_idx];
        for (uint32_t outer = gap; outer < count; outer++) {
            uint32_t saved = work->weekly_order[outer];
            uint32_t inner = outer;
            while (inner >= gap && postshadow_export_weekly_before(work, saved, work->weekly_order[inner - gap])) {
                work->weekly_order[inner] = work->weekly_order[inner - gap];
                inner -= gap;
            }
            work->weekly_order[inner] = saved;
        }
    }
}

static int postshadow_cmp_chan_lang(uint8_t left_chan, const char left_lang[2],
                                    uint8_t right_chan, const char right_lang[2]) {
    if (left_chan != right_chan) return left_chan < right_chan ? -1 : 1;
    return memcmp(left_lang, right_lang, EDITORIAL_LANG_BYTES);
}

static int postshadow_cmp_draft_week(const postshadow_draft_item *draft, const postshadow_export_record *exp,
                                     int32_t week_day) {
    int base = postshadow_cmp_chan_lang(draft->effective_channel, draft->entry->lang, exp->channel, exp->lang);
    if (base != 0) return base;
    if (draft->week_day != week_day) return draft->week_day < week_day ? -1 : 1;
    return 0;
}

static postshadow_span postshadow_find_planned_span(postshadow_work *work, postshadow_week_cursor *cursor,
                                                    const postshadow_export_record *exp, int32_t week_day) {
    postshadow_span span = {0, 0};
    while (cursor->planned_pos < cursor->planned_count) {
        const postshadow_draft_item *draft = &work->drafts[work->weekly_planned[cursor->planned_pos]];
        if (postshadow_cmp_draft_week(draft, exp, week_day) >= 0) break;
        cursor->planned_pos += 1u;
        work->match_steps += 1u;
    }
    span.start = cursor->planned_pos;
    while (cursor->planned_pos < cursor->planned_count) {
        const postshadow_draft_item *draft = &work->drafts[work->weekly_planned[cursor->planned_pos]];
        if (postshadow_cmp_draft_week(draft, exp, week_day) != 0) break;
        cursor->planned_pos += 1u;
        work->match_steps += 1u;
    }
    span.end = cursor->planned_pos;
    return span;
}

static void postshadow_advance_unplanned(postshadow_work *work, postshadow_week_cursor *cursor,
                                         const postshadow_export_record *exp) {
    while (cursor->unplanned_pos < cursor->unplanned_count) {
        const postshadow_draft_item *draft = &work->drafts[work->weekly_unplanned[cursor->unplanned_pos]];
        if (postshadow_cmp_chan_lang(draft->effective_channel, draft->entry->lang, exp->channel, exp->lang) >= 0) {
            break;
        }
        cursor->unplanned_pos += 1u;
        work->match_steps += 1u;
    }
}

static void postshadow_shift_due_group(postshadow_work *work, uint32_t *right_head, uint32_t right_end,
                                       uint32_t *left_len) {
    int64_t group_due = work->drafts[work->weekly_planned[*right_head]].due_utc;
    uint32_t group_end = *right_head + 1u;
    while (group_end < right_end && work->drafts[work->weekly_planned[group_end]].due_utc == group_due) {
        group_end += 1u;
        work->match_steps += 1u;
    }
    for (uint32_t cursor = group_end; cursor > *right_head; cursor--) {
        work->weekly_left[*left_len] = work->weekly_planned[cursor - 1u];
        *left_len += 1u;
        work->match_steps += 1u;
    }
    *right_head = group_end;
}

static int32_t postshadow_pop_closer(postshadow_work *work, int64_t pub_utc,
                                     uint32_t *right_head, uint32_t *left_len) {
    uint32_t left_idx = work->weekly_left[*left_len - 1u];
    uint32_t right_idx = work->weekly_planned[*right_head];
    uint64_t left_dist = postshadow_abs_time_diff(work->drafts[left_idx].due_utc, pub_utc);
    uint64_t right_dist = postshadow_abs_time_diff(work->drafts[right_idx].due_utc, pub_utc);
    if (left_dist <= right_dist) {
        *left_len -= 1u;
        return (int32_t)left_idx;
    }
    *right_head += 1u;
    return (int32_t)right_idx;
}

static int32_t postshadow_next_planned_match(postshadow_work *work, int64_t pub_utc,
                                             postshadow_match_state *state) {
    while (state->right_head < state->right_end &&
           work->drafts[work->weekly_planned[state->right_head]].due_utc <= pub_utc) {
        postshadow_shift_due_group(work, &state->right_head, state->right_end, &state->left_len);
    }
    if (state->left_len == 0 && state->right_head >= state->right_end) return -1;
    if (state->left_len == 0) return (int32_t)work->weekly_planned[state->right_head++];
    if (state->right_head >= state->right_end) return (int32_t)work->weekly_left[--state->left_len];
    return postshadow_pop_closer(work, pub_utc, &state->right_head, &state->left_len);
}

static void postshadow_match_planned_week(postshadow_span rec_span, postshadow_span draft_span,
                                          const postshadow_options *options, postshadow_work *work) {
    postshadow_match_state state = {draft_span.start, draft_span.end, 0};
    for (uint32_t pos = rec_span.start; pos < rec_span.end; pos++) {
        uint32_t exp_index = work->weekly_order[pos];
        int64_t pub_utc = work->exported.records[exp_index].published_utc;
        int32_t chosen = postshadow_next_planned_match(work, pub_utc, &state);
        work->match_steps += 1u;
        work->report.weekly_compared += 1u;
        postshadow_emit_export_match(exp_index, chosen, options, work);
    }
}

static void postshadow_match_unplanned_week(postshadow_span rec_span, postshadow_week_cursor *cursor,
                                            const postshadow_options *options, postshadow_work *work) {
    for (uint32_t pos = rec_span.start; pos < rec_span.end; pos++) {
        uint32_t exp_index = work->weekly_order[pos];
        const postshadow_export_record *exp = &work->exported.records[exp_index];
        int32_t chosen = -1;
        postshadow_advance_unplanned(work, cursor, exp);
        if (cursor->unplanned_pos < cursor->unplanned_count) {
            const postshadow_draft_item *draft = &work->drafts[work->weekly_unplanned[cursor->unplanned_pos]];
            if (postshadow_cmp_chan_lang(draft->effective_channel, draft->entry->lang,
                                         exp->channel, exp->lang) == 0) {
                chosen = (int32_t)work->weekly_unplanned[cursor->unplanned_pos];
                cursor->unplanned_pos += 1u;
            }
        }
        work->match_steps += 1u;
        work->report.weekly_compared += 1u;
        postshadow_emit_export_match(exp_index, chosen, options, work);
    }
}

static void postshadow_fill_weekly_buckets(postshadow_work *work, postshadow_week_cursor *cursor) {
    memset(cursor, 0, sizeof *cursor);
    for (uint32_t index = 0; index < work->draft_count; index++) {
        if (work->drafts[index].is_weekly == 0) continue;
        if (work->drafts[index].has_due != 0) {
            work->weekly_planned[cursor->planned_count] = index;
            cursor->planned_count += 1u;
        } else {
            work->weekly_unplanned[cursor->unplanned_count] = index;
            cursor->unplanned_count += 1u;
        }
    }
    postshadow_sort_draft_indices(work, work->weekly_planned, cursor->planned_count, true);
    postshadow_sort_draft_indices(work, work->weekly_unplanned, cursor->unplanned_count, false);
}

static postshadow_span postshadow_next_record_week(const postshadow_work *work, uint32_t start, uint32_t total) {
    uint32_t first_idx = work->weekly_order[start];
    const postshadow_export_record *first = &work->exported.records[first_idx];
    int32_t week_day = work->export_weeks[first_idx];
    uint32_t end = start + 1u;
    while (end < total) {
        uint32_t next_idx = work->weekly_order[end];
        const postshadow_export_record *next = &work->exported.records[next_idx];
        if (postshadow_cmp_chan_lang(first->channel, first->lang, next->channel, next->lang) != 0) break;
        if (work->export_weeks[next_idx] != week_day) break;
        end += 1u;
    }
    return (postshadow_span){start, end};
}

void postshadow_compare_weekly_all(const postshadow_scope_range *range, const postshadow_options *options,
                                   postshadow_work *work) {
    postshadow_week_cursor cursor;
    uint32_t pos = 0;
    if (range->weekly_count == 0) return;
    postshadow_fill_weekly_buckets(work, &cursor);
    postshadow_sort_weekly_exports(work, range->weekly_count);
    while (pos < range->weekly_count) {
        postshadow_span rec_span = postshadow_next_record_week(work, pos, range->weekly_count);
        uint32_t exp_index = work->weekly_order[rec_span.start];
        const postshadow_export_record *exp = &work->exported.records[exp_index];
        postshadow_span draft_span = postshadow_find_planned_span(work, &cursor, exp, work->export_weeks[exp_index]);
        if (draft_span.end > draft_span.start) {
            postshadow_match_planned_week(rec_span, draft_span, options, work);
        } else {
            postshadow_match_unplanned_week(rec_span, &cursor, options, work);
        }
        pos = rec_span.end;
    }
}

static void postshadow_reset_compare(const postshadow_log_view *log_view, const postshadow_options *options,
                                     postshadow_work *work) {
    memset(&work->report, 0, sizeof work->report);
    memset(work->matched_drafts, 0, sizeof work->matched_drafts);
    memset(work->draft_hash, 0, sizeof work->draft_hash);
    work->match_steps = 0;
    work->report.channel_map = options->channel_map;
    if (log_view->zone != NULL) work->zone = *log_view->zone;
    else memset(&work->zone, 0, sizeof work->zone);
}

void postshadow_compare_view(const postshadow_log_view *log_view, const postshadow_options *options,
                             postshadow_work *work) {
    postshadow_scope_range range;
    if (log_view == NULL || options == NULL || work == NULL) return;
    postshadow_reset_compare(log_view, options, work);
    postshadow_build_scope(log_view, options, work, &range);
    postshadow_collect_drafts_view(log_view, options, work);
    for (uint32_t pos = 0; pos < range.event_count; pos++) {
        uint32_t exp_index = work->event_order[pos];
        int32_t found = postshadow_hash_find_event(work, &work->exported.records[exp_index]);
        postshadow_emit_export_match(exp_index, found, options, work);
    }
    postshadow_compare_weekly_all(&range, options, work);
    postshadow_collect_extras_view(&range, work);
    postshadow_sort_report_pairs(&work->report);
}
