#include <string.h>

#include "tools/postshadow/src/postshadow_internal.h"

typedef struct diff_outcome {
    uint32_t text_offset;
    uint8_t mask;
    uint8_t reserved[3];
} diff_outcome;

static bool is_active_post_state(uint8_t state) {
    if (state == EDITORIAL_POST_DRAFT) return true;
    if (state == EDITORIAL_POST_APPROVED_STATE) return true;
    return state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool same_post_triple(const posts_entry *left, const posts_entry *right) {
    if (left->channel != right->channel) return false;
    if (left->lang[0] != right->lang[0] || left->lang[1] != right->lang[1]) return false;
    return memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES) == 0;
}

static bool draft_is_newer(const posts_entry *cand, uint32_t cand_slot, const postshadow_draft_item *prev) {
    if (cand->revision != prev->entry->revision) return cand->revision > prev->entry->revision;
    if (cand->updated_seq != prev->entry->updated_seq) return cand->updated_seq > prev->entry->updated_seq;
    return cand_slot > prev->slot;
}

static void fill_draft_item(const posts_state *posts, const schedule_state *sched, uint32_t slot,
                            postshadow_draft_item *item) {
    const posts_entry *entry = &posts->entries[slot];
    core_str_t text = posts_text_of(posts, entry->post_id);
    int64_t due_utc = 0;
    item->entry = entry;
    item->text = text.len > 0 ? text.ptr : "";
    item->slot = slot;
    item->has_due = 0;
    item->due_utc = 0;
    if (sched != NULL && schedule_due_utc(sched, entry->post_id, &due_utc)) {
        item->has_due = 1;
        item->due_utc = due_utc;
    } else if (entry->state == EDITORIAL_POST_SCHEDULED_STATE) {
        item->has_due = 1;
        item->due_utc = entry->due_utc;
    }
}

static void store_draft_slot(const posts_state *posts, const schedule_state *sched, uint32_t slot,
                             postshadow_work *work) {
    const posts_entry *entry = &posts->entries[slot];
    if (entry->channel < 1 || entry->channel > EDITORIAL_CHANNELS_MAX) return;
    if (entry->text_bytes > EDITORIAL_TEXT_MAX || entry->image_count > EDITORIAL_IMAGES_MAX) return;
    for (uint32_t index = 0; index < work->draft_count; index++) {
        if (!same_post_triple(work->drafts[index].entry, entry)) continue;
        if (draft_is_newer(entry, slot, &work->drafts[index])) {
            fill_draft_item(posts, sched, slot, &work->drafts[index]);
        }
        return;
    }
    if (work->draft_count < POSTS_CAP) {
        fill_draft_item(posts, sched, slot, &work->drafts[work->draft_count]);
        work->draft_count += 1;
    }
}

void postshadow_collect_drafts(const posts_state *posts, const schedule_state *sched, postshadow_work *work) {
    work->draft_count = 0;
    if (posts == NULL) return;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        if (!is_active_post_state(posts->entries[slot].state)) continue;
        store_draft_slot(posts, sched, slot, work);
    }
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

static uint64_t abs_time_diff(int64_t left, int64_t right) {
    uint64_t left_bits = 0;
    uint64_t right_bits = 0;
    memcpy(&left_bits, &left, sizeof left_bits);
    memcpy(&right_bits, &right, sizeof right_bits);
    if (left >= right) return left_bits - right_bits;
    return right_bits - left_bits;
}

static void add_counts_for_mask(postshadow_channel_counts *counts, uint8_t diff_mask) {
    if (diff_mask == POSTSHADOW_DIFF_NONE) {
        counts->match += 1;
        return;
    }
    if ((diff_mask & POSTSHADOW_DIFF_TEXT) != 0) counts->text_differs += 1;
    if ((diff_mask & POSTSHADOW_DIFF_TIME) != 0) counts->time_differs += 1;
    if ((diff_mask & POSTSHADOW_DIFF_IMAGES) != 0) counts->images_differs += 1;
    if ((diff_mask & POSTSHADOW_DIFF_MISSING) != 0) counts->missing += 1;
    if ((diff_mask & POSTSHADOW_DIFF_EXTRA) != 0) counts->extra += 1;
}

static void record_pair_result(postshadow_report *report, const postshadow_pair *pair) {
    uint8_t chan_idx = (uint8_t)(pair->channel - 1u);
    add_counts_for_mask(&report->per_channel[chan_idx], pair->diff_mask);
    add_counts_for_mask(&report->total, pair->diff_mask);
    if (pair->diff_mask == POSTSHADOW_DIFF_NONE) return;
    report->non_matching += 1;
    if (report->pair_count < POSTSHADOW_MAX_PAIRS) {
        report->pairs[report->pair_count] = *pair;
        report->pair_count += 1;
    }
}

static int32_t find_matching_draft(const postshadow_work *work, const postshadow_export_record *exp) {
    for (uint32_t index = 0; index < work->draft_count; index++) {
        const posts_entry *entry = work->drafts[index].entry;
        if (entry->channel != exp->channel) continue;
        if (entry->lang[0] != exp->lang[0] || entry->lang[1] != exp->lang[1]) continue;
        if (memcmp(entry->event_id, exp->event_id, EDITORIAL_ID_BYTES) == 0) return (int32_t)index;
    }
    return -1;
}

static diff_outcome diff_matched_pair(const postshadow_draft_item *draft, uint32_t exp_index,
                                      const postshadow_options *options, postshadow_work *work) {
    const postshadow_export_record *exp = &work->exported.records[exp_index];
    postshadow_text_pair texts = {.left = {draft->text, draft->entry->text_bytes},
                                  .right = {work->exported.texts[exp_index], exp->text_bytes}};
    postshadow_text_diff tdiff;
    diff_outcome outcome = {0, POSTSHADOW_DIFF_NONE, {0, 0, 0}};
    if (!postshadow_compare_texts(texts, &options->text, &work->text_scratch, &tdiff) || !tdiff.equal) {
        outcome.mask = (uint8_t)(outcome.mask | POSTSHADOW_DIFF_TEXT);
        outcome.text_offset = tdiff.offset;
    }
    if (draft->has_due != 0 && abs_time_diff(draft->due_utc, exp->published_utc) > options->tolerance_s) {
        outcome.mask = (uint8_t)(outcome.mask | POSTSHADOW_DIFF_TIME);
    }
    if (!postshadow_images_equal(draft->entry->images, draft->entry->image_count, exp->images, exp->image_count)) {
        outcome.mask = (uint8_t)(outcome.mask | POSTSHADOW_DIFF_IMAGES);
    }
    return outcome;
}

static void init_export_pair(const postshadow_export_record *exp, uint32_t exp_index, postshadow_pair *pair) {
    memset(pair, 0, sizeof *pair);
    memcpy(pair->event_id, exp->event_id, EDITORIAL_ID_BYTES);
    pair->channel = exp->channel;
    pair->lang[0] = exp->lang[0];
    pair->lang[1] = exp->lang[1];
    pair->export_index = exp_index;
    pair->has_export = 1;
}

static void compare_one_export(uint32_t exp_index, const postshadow_options *options, postshadow_work *work) {
    const postshadow_export_record *exp = &work->exported.records[exp_index];
    int32_t found = find_matching_draft(work, exp);
    postshadow_pair pair;
    init_export_pair(exp, exp_index, &pair);
    if (found < 0) {
        pair.diff_mask = POSTSHADOW_DIFF_MISSING;
    } else {
        uint32_t draft_idx = (uint32_t)found;
        diff_outcome outcome = diff_matched_pair(&work->drafts[draft_idx], exp_index, options, work);
        work->matched_drafts[draft_idx] = true;
        pair.has_draft = 1;
        pair.draft_slot = work->drafts[draft_idx].slot;
        pair.diff_mask = outcome.mask;
        pair.text_offset = outcome.text_offset;
    }
    record_pair_result(&work->report, &pair);
}

static bool pair_before(const postshadow_pair *left, const postshadow_pair *right) {
    int cmp_id;
    if (left->channel != right->channel) return left->channel < right->channel;
    cmp_id = memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES);
    if (cmp_id != 0) return cmp_id < 0;
    return memcmp(left->lang, right->lang, EDITORIAL_LANG_BYTES) < 0;
}

static void sort_pairs(postshadow_report *report) {
    static const uint32_t gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};
    uint32_t count = report->pair_count;
    for (size_t gidx = 0; gidx < sizeof gaps / sizeof gaps[0]; gidx++) {
        uint32_t gap = gaps[gidx];
        for (uint32_t outer = gap; outer < count; outer++) {
            postshadow_pair saved = report->pairs[outer];
            uint32_t inner = outer;
            while (inner >= gap && pair_before(&saved, &report->pairs[inner - gap])) {
                report->pairs[inner] = report->pairs[inner - gap];
                inner -= gap;
            }
            report->pairs[inner] = saved;
        }
    }
}

static void collect_extras(postshadow_work *work) {
    if (work->exported.count == 0) return;
    for (uint32_t index = 0; index < work->draft_count; index++) {
        const posts_entry *entry = work->drafts[index].entry;
        postshadow_pair pair;
        if (work->matched_drafts[index]) continue;
        if (entry->event_start_utc < work->exported.min_published_utc) continue;
        if (entry->event_start_utc > work->exported.max_published_utc) continue;
        memset(&pair, 0, sizeof pair);
        memcpy(pair.event_id, entry->event_id, EDITORIAL_ID_BYTES);
        pair.channel = entry->channel;
        pair.lang[0] = entry->lang[0];
        pair.lang[1] = entry->lang[1];
        pair.draft_slot = work->drafts[index].slot;
        pair.has_draft = 1;
        pair.diff_mask = POSTSHADOW_DIFF_EXTRA;
        record_pair_result(&work->report, &pair);
    }
}

void postshadow_compare_states(const posts_state *posts, const schedule_state *sched,
                               const postshadow_options *options, postshadow_work *work) {
    if (options == NULL || work == NULL) return;
    memset(&work->report, 0, sizeof work->report);
    memset(work->matched_drafts, 0, sizeof work->matched_drafts);
    postshadow_collect_drafts(posts, sched, work);
    for (uint32_t index = 0; index < work->exported.count; index++) {
        compare_one_export(index, options, work);
    }
    collect_extras(work);
    sort_pairs(&work->report);
}
