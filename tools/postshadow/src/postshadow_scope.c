#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"

void postshadow_set_draft_week(const postshadow_log_view *log_view, postshadow_draft_item *item) {
    const int64_t planned_utc = item->has_due != 0 ? item->due_utc : item->entry->event_start_utc;
    item->week_day = POSTSHADOW_NO_WEEK;
    if (item->is_weekly != 0 && item->has_due == 0) return;
    if (!postshadow_week_monday_from_utc(log_view->zone, planned_utc, &item->week_day)) item->week_day = POSTSHADOW_NO_WEEK;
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

static void postshadow_take_record(postshadow_work *work, postshadow_scope_range *range, uint32_t index) {
    const postshadow_export_record *rec = &work->exported.records[index];
    postshadow_update_range(range, rec->published_utc, work->export_weeks[index]);
    if (rec->is_weekly != 0) {
        work->weekly_order[range->weekly_count] = index;
        range->weekly_count += 1u;
    } else {
        work->event_order[range->event_count] = index;
        range->event_count += 1u;
    }
}

void postshadow_build_scope(const postshadow_log_view *log_view, const postshadow_options *options,
                            postshadow_work *work, postshadow_scope_range *range) {
    postshadow_open_range(options, range);
    for (uint32_t index = 0; index < work->exported.count; index++) {
        const postshadow_export_record *rec = &work->exported.records[index];
        int32_t week_day = 0;
        if (!postshadow_week_monday_from_utc(log_view->zone, rec->published_utc, &week_day)) continue;
        work->export_weeks[index] = week_day;
        if (options->has_filter_week && week_day != options->filter_week_day) {
            work->report.outside_week += 1u;
            continue;
        }
        postshadow_take_record(work, range, index);
    }
}

static bool postshadow_is_closed_state(uint8_t state) {
    return state == EDITORIAL_POST_STALE_STATE || state == EDITORIAL_POST_REJECTED_STATE || state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static bool postshadow_is_asked(const postshadow_log_view *log_view, const postshadow_options *options, uint32_t slot) {
    postshadow_draft_item item;
    if (!options->has_filter_week) return true;
    postshadow_fill_draft_item(log_view->posts, log_view->sched, slot, &item);
    postshadow_set_draft_week(log_view, &item);
    return item.week_day == POSTSHADOW_NO_WEEK || item.week_day == options->filter_week_day;
}

void postshadow_count_uncompared(const postshadow_log_view *log_view, const postshadow_options *options,
                                 postshadow_report *report) {
    if (log_view->posts == NULL) return;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &log_view->posts->entries[slot];
        const bool is_planned = entry->state == EDITORIAL_POST_SCHEDULED_STATE;
        const bool is_replaced = postshadow_channel_map_target(&options->channel_map, entry->channel) == 0;
        if (!postshadow_is_closed_state(entry->state) && !(is_planned && is_replaced)) continue;
        if (!postshadow_is_asked(log_view, options, slot)) continue;
        if (is_planned) report->replaced_planned += 1u;
        else report->closed_here += 1u;
    }
}

void postshadow_count_left_here(const postshadow_options *options, postshadow_work *work) {
    for (uint32_t index = 0; index < work->draft_count; index++) {
        const int32_t week_day = work->drafts[index].week_day;
        if (work->matched_drafts[index]) continue;
        if (options->has_filter_week && week_day != POSTSHADOW_NO_WEEK && week_day != options->filter_week_day) continue;
        work->report.left_here += 1u;
    }
}

static bool postshadow_closed_is_of_week(const postshadow_log_view *log_view, const posts_entry *entry,
                                         const postshadow_pair *pair, const postshadow_work *work) {
    const postshadow_export_record *exp = &work->exported.records[pair->export_index];
    const core_str_t text = posts_text_of(log_view->posts, entry->post_id);
    int32_t week_day = POSTSHADOW_NO_WEEK;
    if (!posting_approval_has_no_event(entry->event_id)) return false;
    if (entry->due_utc != 0 && postshadow_week_monday_from_utc(log_view->zone, entry->due_utc, &week_day)) {
        return week_day == work->export_weeks[pair->export_index];
    }
    return text.len == exp->text_bytes && memcmp(text.ptr, work->exported.texts[pair->export_index], text.len) == 0;
}

static bool postshadow_closed_is_of(const postshadow_log_view *log_view, const posts_entry *entry,
                                    const postshadow_pair *pair, const postshadow_work *work) {
    if (!postshadow_is_closed_state(entry->state) || memcmp(entry->lang, pair->lang, EDITORIAL_LANG_BYTES) != 0) return false;
    if (postshadow_channel_map_target(&work->report.channel_map, entry->channel) != pair->export_channel) return false;
    if (pair->is_weekly != 0) return postshadow_closed_is_of_week(log_view, entry, pair, work);
    return memcmp(entry->event_id, pair->event_id, EDITORIAL_ID_BYTES) == 0;
}

static void postshadow_name_closed_of(const postshadow_log_view *log_view, postshadow_pair *pair, postshadow_work *work) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &log_view->posts->entries[slot];
        if (work->named_closed[slot] || !postshadow_closed_is_of(log_view, entry, pair, work)) continue;
        work->named_closed[slot] = true;
        work->report.sent_but_closed += 1u;
        pair->diff_mask |= POSTSHADOW_DIFF_CLOSED;
        memcpy(pair->post_id, entry->post_id, EDITORIAL_ID_BYTES);
        return;
    }
}

void postshadow_name_closed(const postshadow_log_view *log_view, postshadow_work *work) {
    memset(work->named_closed, 0, sizeof work->named_closed);
    if (log_view->posts == NULL) return;
    for (uint32_t index = 0; index < work->report.pair_count; index++) {
        postshadow_pair *pair = &work->report.pairs[index];
        if (pair->diff_mask == POSTSHADOW_DIFF_MISSING) postshadow_name_closed_of(log_view, pair, work);
    }
}

postshadow_status postshadow_status_of(const postshadow_report *report) {
    if (report->non_matching > report->sent_but_closed) return POSTSHADOW_DIFF;
    if (report->sent_but_closed != 0) return POSTSHADOW_LEFT_OVER;
    if (report->total.match == 0) return POSTSHADOW_NOTHING;
    if (report->outside_week != 0 || report->replaced_planned != 0 || report->left_here != 0) return POSTSHADOW_LEFT_OVER;
    return POSTSHADOW_OK;
}

int postshadow_exit_of(postshadow_status status) {
    if (status == POSTSHADOW_OK) return POSTSHADOW_EXIT_MATCH;
    if (status == POSTSHADOW_DIFF) return POSTSHADOW_EXIT_DIFF;
    if (status == POSTSHADOW_NOTHING) return POSTSHADOW_EXIT_NOTHING;
    if (status == POSTSHADOW_LEFT_OVER) return POSTSHADOW_EXIT_LEFT_OVER;
    if (status == POSTSHADOW_ERR_NO_ZONE) return POSTSHADOW_EXIT_NO_ZONE;
    return POSTSHADOW_EXIT_BAD_INPUT;
}
