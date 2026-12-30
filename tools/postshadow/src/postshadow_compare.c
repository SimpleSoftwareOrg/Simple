#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"

bool postshadow_is_active_state(uint8_t state) {
    if (state == EDITORIAL_POST_DRAFT) return true;
    if (state == EDITORIAL_POST_APPROVED_STATE) return true;
    return state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool postshadow_draft_is_newer(const posts_entry *cand, uint32_t cand_slot, const postshadow_draft_item *prev) {
    if (cand->revision != prev->entry->revision) return cand->revision > prev->entry->revision;
    if (cand->updated_seq != prev->entry->updated_seq) return cand->updated_seq > prev->entry->updated_seq;
    return cand_slot > prev->slot;
}

static void postshadow_fill_draft_due(const posts_entry *entry, const schedule_state *sched,
                                    postshadow_draft_item *item) {
    int64_t due_utc = 0;
    item->has_due = 0;
    item->due_utc = 0;
    if (sched != NULL && schedule_due_utc(sched, entry->post_id, &due_utc)) {
        item->has_due = 1u;
        item->due_utc = due_utc;
    } else if (entry->state == EDITORIAL_POST_SCHEDULED_STATE) {
        item->has_due = 1u;
        item->due_utc = entry->due_utc;
    }
}

void postshadow_fill_draft_item(const posts_state *posts, const schedule_state *sched, uint32_t slot,
                                postshadow_draft_item *item) {
    const posts_entry *entry = &posts->entries[slot];
    core_str_t text = posts_text_of(posts, entry->post_id);
    memset(item, 0, sizeof *item);
    item->entry = entry;
    item->text = text.len > 0 ? text.ptr : "";
    item->slot = slot;
    item->is_weekly = posting_approval_has_no_event(entry->event_id) ? 1u : 0u;
    item->effective_channel = entry->channel;
    postshadow_fill_draft_due(entry, sched, item);
}

bool postshadow_images_equal(const char left[EDITORIAL_IMAGES_BYTES], uint8_t left_count,
                             const char right[EDITORIAL_IMAGES_BYTES], uint8_t right_count) {
    if (left_count != right_count || left_count > EDITORIAL_IMAGES_MAX) return false;
    for (uint8_t index = 0; index < left_count; index++) {
        size_t offset = (size_t)index * EDITORIAL_IMAGE_NAME_BYTES;
        if (memcmp(left + offset, right + offset, EDITORIAL_IMAGE_NAME_BYTES) != 0) return false;
    }
    return true;
}

uint64_t postshadow_abs_time_diff(int64_t left, int64_t right) {
    uint64_t left_bits = 0;
    uint64_t right_bits = 0;
    memcpy(&left_bits, &left, sizeof left_bits);
    memcpy(&right_bits, &right, sizeof right_bits);
    if (left >= right) return left_bits - right_bits;
    return right_bits - left_bits;
}

static void postshadow_add_counts_for_mask(postshadow_channel_counts *counts, uint8_t diff_mask) {
    if (diff_mask == POSTSHADOW_DIFF_NONE) {
        counts->match += 1u;
        return;
    }
    if ((diff_mask & POSTSHADOW_DIFF_TEXT) != 0) counts->text_differs += 1u;
    if ((diff_mask & POSTSHADOW_DIFF_TIME) != 0) counts->time_differs += 1u;
    if ((diff_mask & POSTSHADOW_DIFF_IMAGES) != 0) counts->images_differs += 1u;
    if ((diff_mask & POSTSHADOW_DIFF_NOT_PLANNED) != 0) counts->not_planned += 1u;
    if ((diff_mask & POSTSHADOW_DIFF_MISSING) != 0) counts->missing += 1u;
    if ((diff_mask & POSTSHADOW_DIFF_EXTRA) != 0) counts->extra += 1u;
}

void postshadow_record_pair_result(postshadow_report *report, const postshadow_pair *pair) {
    uint8_t chan_idx = (uint8_t)(pair->channel - 1u);
    postshadow_add_counts_for_mask(&report->per_channel[chan_idx], pair->diff_mask);
    postshadow_add_counts_for_mask(&report->total, pair->diff_mask);
    if (pair->diff_mask == POSTSHADOW_DIFF_NONE) {
        if (pair->time_off_s > report->largest_off_s) report->largest_off_s = pair->time_off_s;
        return;
    }
    report->non_matching += 1u;
    if (report->pair_count < POSTSHADOW_MAX_PAIRS) {
        report->pairs[report->pair_count] = *pair;
        report->pair_count += 1u;
        if (pair->has_export != 0u && pair->export_index < POSTSHADOW_MAX_RECORDS) {
            report->pair_of_export[pair->export_index] = report->pair_count;
        }
    }
}

static void postshadow_diff_plan(const postshadow_draft_item *draft, int64_t published_utc, uint64_t tolerance_s,
                                 postshadow_diff_outcome *outcome) {
    if (draft->entry->state != EDITORIAL_POST_SCHEDULED_STATE) outcome->mask |= POSTSHADOW_DIFF_NOT_PLANNED;
    if (draft->has_due == 0) return;
    outcome->time_off_s = postshadow_abs_time_diff(draft->due_utc, published_utc);
    outcome->is_sent_later = published_utc > draft->due_utc ? 1u : 0u;
    if (outcome->time_off_s > tolerance_s) outcome->mask |= POSTSHADOW_DIFF_TIME;
}

postshadow_diff_outcome postshadow_diff_matched_pair(const postshadow_draft_item *draft, uint32_t exp_index,
                                                   const postshadow_options *options, postshadow_work *work) {
    const postshadow_export_record *exp = &work->exported.records[exp_index];
    postshadow_text_pair texts = {.left = {draft->text, draft->entry->text_bytes},
                                  .right = {work->exported.texts[exp_index], exp->text_bytes}};
    postshadow_text_diff tdiff;
    postshadow_diff_outcome outcome = {.mask = POSTSHADOW_DIFF_NONE};
    if (!postshadow_compare_texts(texts, &options->text, &work->text_scratch, &tdiff) || !tdiff.equal) {
        outcome.mask = (uint8_t)(outcome.mask | POSTSHADOW_DIFF_TEXT);
        outcome.text_offset = tdiff.offset;
    }
    postshadow_diff_plan(draft, exp->published_utc, options->tolerance_s, &outcome);
    if (!postshadow_images_equal(draft->entry->images, draft->entry->image_count, exp->images, exp->image_count)) {
        outcome.mask = (uint8_t)(outcome.mask | POSTSHADOW_DIFF_IMAGES);
    }
    return outcome;
}

static bool postshadow_pair_before(const postshadow_pair *left, const postshadow_pair *right) {
    int cmp_val;
    if (left->channel != right->channel) return left->channel < right->channel;
    cmp_val = memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES);
    if (cmp_val != 0) return cmp_val < 0;
    cmp_val = memcmp(left->lang, right->lang, EDITORIAL_LANG_BYTES);
    if (cmp_val != 0) return cmp_val < 0;
    if (left->ref_utc != right->ref_utc) return left->ref_utc < right->ref_utc;
    if (left->has_export != right->has_export) return left->has_export > right->has_export;
    return memcmp(left->post_id, right->post_id, EDITORIAL_ID_BYTES) < 0;
}

void postshadow_sort_report_pairs(postshadow_report *report) {
    static const uint32_t gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};
    uint32_t count = report->pair_count;
    for (size_t gap_idx = 0; gap_idx < sizeof gaps / sizeof gaps[0]; gap_idx++) {
        uint32_t gap = gaps[gap_idx];
        for (uint32_t outer = gap; outer < count; outer++) {
            postshadow_pair saved = report->pairs[outer];
            uint32_t inner = outer;
            while (inner >= gap && postshadow_pair_before(&saved, &report->pairs[inner - gap])) {
                report->pairs[inner] = report->pairs[inner - gap];
                inner -= gap;
            }
            report->pairs[inner] = saved;
        }
    }
}

static bool postshadow_draft_in_extra_range(const postshadow_draft_item *draft, const postshadow_scope_range *range) {
    if (draft->week_day == POSTSHADOW_NO_WEEK) return false;
    if (draft->is_weekly != 0 || range->is_one_week != 0) {
        return draft->week_day >= range->min_week && draft->week_day <= range->max_week;
    }
    return draft->entry->event_start_utc >= range->min_utc && draft->entry->event_start_utc <= range->max_utc;
}

static void postshadow_emit_extra_draft(const postshadow_draft_item *draft, postshadow_report *report) {
    postshadow_pair pair;
    memset(&pair, 0, sizeof pair);
    memcpy(pair.event_id, draft->entry->event_id, EDITORIAL_ID_BYTES);
    memcpy(pair.post_id, draft->entry->post_id, EDITORIAL_ID_BYTES);
    pair.ref_utc = draft->is_weekly != 0 ? draft->due_utc : draft->entry->event_start_utc;
    pair.channel = draft->entry->channel;
    pair.export_channel = draft->effective_channel;
    pair.lang[0] = draft->entry->lang[0];
    pair.lang[1] = draft->entry->lang[1];
    pair.draft_slot = draft->slot;
    pair.has_draft = 1u;
    pair.is_weekly = draft->is_weekly;
    pair.diff_mask = POSTSHADOW_DIFF_EXTRA;
    postshadow_record_pair_result(report, &pair);
}

void postshadow_collect_extras_view(const postshadow_scope_range *range, postshadow_work *work) {
    if (range->total_count == 0 && range->is_one_week == 0) return;
    for (uint32_t index = 0; index < work->draft_count; index++) {
        if (work->matched_drafts[index]) continue;
        if (!postshadow_draft_in_extra_range(&work->drafts[index], range)) continue;
        postshadow_emit_extra_draft(&work->drafts[index], &work->report);
        work->matched_drafts[index] = true;
    }
}
