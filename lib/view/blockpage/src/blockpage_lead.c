#include "lib/view/blockpage/lead/blockpage_lead.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

bool blockpage_lead_active(const blockpage_block *block) {
    if (!block->card || block->self_titled) return false;
    return blockpage_says(block->leads[0]) && blockpage_says(block->leads[1]);
}

static void blockpage_lead_line(blockpage_work *work, const blockpage_lead_sum *sum) {
    blockpage_lead_words(&work->text, work->block->leads, sum, BLOCKPAGE_TITLE_BYTES);
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr("# "));
    blockpage_clean(&work->words, core_buf_str(&work->text), BLOCKPAGE_TITLE_BYTES);
    frame_put(&work->data, ",'_lead':[{'text':", work->key);
    frame_put_string(&work->data, core_buf_str(&work->words));
    frame_put(&work->data, "}]", work->key);
    work->extra++;
}

void blockpage_lead_data(blockpage_work *work) {
    blockpage_lead_sum sum;
    blockpage_lead_tally(work->block->sources, work->block->source_count, &sum);
    if (sum.all_read && sum.total > 0) {
        blockpage_lead_line(work, &sum);
        frame_put(&work->data, ",'_calm':[],'_boxes':[{}],'_heads':[],'_tone':'warning'", work->key);
        return;
    }
    if (sum.all_read && !blockpage_says(work->block->missing)) {
        frame_put(&work->data, ",'_lead':[]", work->key);
        work->extra += blockpage_lead_calm(&work->data, work->key, work->block->sources, work->block->source_count);
        frame_put(&work->data, ",'_boxes':[],'_heads':[],'_tone':''", work->key);
        return;
    }
    frame_put(&work->data, ",'_lead':[],'_calm':[],'_boxes':[{}],'_heads':[{}],'_tone':''", work->key);
}
