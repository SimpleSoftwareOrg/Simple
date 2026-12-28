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

typedef struct postshadow_closed_ask {
    const postshadow_log_view *log_view;
    const postshadow_options *options;
    postshadow_work *work;
    bool is_by_a_person;
    uint8_t reserved[7];
} postshadow_closed_ask;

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

static bool postshadow_closed_says_the_same(const postshadow_closed_ask *ask, const posts_entry *entry, const postshadow_pair *pair) {
    const postshadow_text_pair texts = {.left = posts_text_of(ask->log_view->posts, entry->post_id),
        .right = {ask->work->exported.texts[pair->export_index], ask->work->exported.records[pair->export_index].text_bytes}};
    postshadow_text_diff found;
    return postshadow_compare_texts(texts, &ask->options->text, &ask->work->text_scratch, &found) && found.equal;
}

static bool postshadow_closed_is_of_week(const postshadow_closed_ask *ask, const posts_entry *entry, const postshadow_pair *pair) {
    int32_t week_day = POSTSHADOW_NO_WEEK;
    if (!posting_approval_has_no_event(entry->event_id)) return false;
    if (entry->due_utc == 0) return postshadow_closed_says_the_same(ask, entry, pair);
    if (!postshadow_week_monday_from_utc(ask->log_view->zone, entry->due_utc, &week_day)) return false;
    return week_day == ask->work->export_weeks[pair->export_index];
}

static bool postshadow_closed_is_of(const postshadow_closed_ask *ask, const posts_entry *entry, const postshadow_pair *pair) {
    if (!postshadow_is_closed_state(entry->state) || memcmp(entry->lang, pair->lang, EDITORIAL_LANG_BYTES) != 0) return false;
    if (postshadow_channel_map_target(&ask->options->channel_map, entry->channel) != pair->export_channel) return false;
    if (pair->is_weekly != 0) return postshadow_closed_is_of_week(ask, entry, pair);
    return memcmp(entry->event_id, pair->event_id, EDITORIAL_ID_BYTES) == 0;
}

static bool postshadow_a_person_closed_it(const postshadow_closed_ask *ask, const posts_entry *entry, const postshadow_pair *pair) {
    return entry->state != EDITORIAL_POST_STALE_STATE && postshadow_closed_says_the_same(ask, entry, pair);
}

static bool postshadow_closed_may_name(const postshadow_closed_ask *ask, const posts_entry *entry, const postshadow_pair *pair) {
    if (ask->is_by_a_person) return postshadow_a_person_closed_it(ask, entry, pair);
    return entry->state != EDITORIAL_POST_STALE_STATE;
}

static void postshadow_name_closed_of(const postshadow_closed_ask *ask, postshadow_pair *pair) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &ask->log_view->posts->entries[slot];
        if (ask->work->named_closed[slot] || !postshadow_closed_is_of(ask, entry, pair)) continue;
        if (!postshadow_closed_may_name(ask, entry, pair)) continue;
        ask->work->named_closed[slot] = true;
        if (ask->is_by_a_person) ask->work->report.sent_but_closed += 1u;
        pair->diff_mask |= POSTSHADOW_DIFF_CLOSED;
        memcpy(pair->post_id, entry->post_id, EDITORIAL_ID_BYTES);
        return;
    }
}

static bool postshadow_has_person_closed(const posts_state *posts) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        uint8_t state = posts->entries[slot].state;
        if (state == EDITORIAL_POST_REJECTED_STATE || state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    }
    return false;
}

static void postshadow_closed_pass(const postshadow_closed_ask *ask) {
    for (uint32_t index = 0; index < ask->work->report.pair_count; index++) {
        postshadow_pair *pair = &ask->work->report.pairs[index];
        if (pair->diff_mask == POSTSHADOW_DIFF_MISSING) postshadow_name_closed_of(ask, pair);
    }
}

void postshadow_name_closed(const postshadow_log_view *log_view, const postshadow_options *options,
                            const postshadow_scope_range *range, postshadow_work *work) {
    postshadow_closed_ask ask = {.log_view = log_view, .options = options, .work = work};
    bool has_closed;
    memset(work->named_closed, 0, sizeof work->named_closed);
    if (log_view->posts == NULL) return;
    has_closed = postshadow_has_person_closed(log_view->posts);
    ask.is_by_a_person = true;
    if (has_closed) postshadow_closed_pass(&ask);
    postshadow_name_held(log_view, options, range, work);
    ask.is_by_a_person = false;
    if (has_closed) postshadow_closed_pass(&ask);
}

postshadow_status postshadow_status_of(const postshadow_report *report) {
    if (report->non_matching > report->sent_but_closed) return POSTSHADOW_DIFF;
    if (report->sent_but_closed != 0) return POSTSHADOW_LEFT_OVER;
    if (report->total.match == 0) return POSTSHADOW_NOTHING;
    if (report->outside_week != 0 || report->replaced_planned != 0 || report->left_here != 0) return POSTSHADOW_LEFT_OVER;
    return POSTSHADOW_OK;
}

int32_t postshadow_exit_of(postshadow_status status) {
    if (status == POSTSHADOW_OK) return POSTSHADOW_EXIT_MATCH;
    if (status == POSTSHADOW_DIFF) return POSTSHADOW_EXIT_DIFF;
    if (status == POSTSHADOW_NOTHING) return POSTSHADOW_EXIT_NOTHING;
    if (status == POSTSHADOW_LEFT_OVER) return POSTSHADOW_EXIT_LEFT_OVER;
    if (status == POSTSHADOW_ERR_NO_ZONE) return POSTSHADOW_EXIT_NO_ZONE;
    return POSTSHADOW_EXIT_BAD_INPUT;
}
