#include "lib/view/blockpage/lead/blockpage_lead.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

static const char blockpage_lead_frame[] =
    ",{'id':'_~__lead','component':'Column','children':{'path':'/~/_lead','componentId':'_~__lead_title'}}"
    ",{'id':'_~__lead_title','component':'Text','text':{'@path':'text'}}"
    ",{'id':'_~__calm','component':'Column','children':{'path':'/~/_calm','componentId':'_~__calm_t'}}"
    ",{'id':'_~__calm_t','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_~__boxes','component':'Column','children':{'path':'/~/_boxes','componentId':'_~__card'}}"
    ",{'id':'_~__card','component':'Card','juiTone':{'@path':'/~/_tone'},'child':'_~__in'}"
    ",{'id':'_~__heads','component':'Column','children':{'path':'/~/_heads','componentId':'_~__title'}}";

bool blockpage_lead_active(const blockpage_block *block) {
    if (!block->card || block->self_titled) return false;
    return blockpage_says(block->leads[0]) && blockpage_says(block->leads[1]);
}

void blockpage_lead_box(blockpage_work *work, bool quiet) {
    if (quiet) frame_put(&work->parts, ",{'id':'_~__body','component':'Column','children':['_~__lead','_~__calm','_~__boxes']}", work->key);
    if (!quiet) frame_put(&work->parts, ",{'id':'_~','component':'Column','children':['_~__lead','_~__calm','_~__boxes']}", work->key);
    frame_put(&work->parts, blockpage_lead_frame, work->key);
    frame_put(&work->parts, ",{'id':'_~__in'", work->key);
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

static void blockpage_lead_calm(blockpage_work *work) {
    const screenframe_source *first = work->block->source_count > 0 ? &work->block->sources[0] : NULL;
    if (first == NULL || first->calm.len == 0) {
        frame_put(&work->data, ",'_calm':[]", work->key);
        return;
    }
    frame_put(&work->data, ",'_calm':[{'text':", work->key);
    frame_put_string(&work->data, first->calm);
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
        blockpage_lead_calm(work);
        frame_put(&work->data, ",'_boxes':[],'_heads':[],'_tone':''", work->key);
        return;
    }
    frame_put(&work->data, ",'_lead':[],'_calm':[],'_boxes':[{}],'_heads':[{}],'_tone':''", work->key);
}
