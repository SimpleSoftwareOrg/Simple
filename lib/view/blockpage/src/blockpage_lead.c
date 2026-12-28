#include "lib/view/blockpage/src/blockpage_internal.h"

static const char blockpage_lead_frame[] =
    ",{'id':'_~__lead','component':'Column','children':{'path':'/~/_lead','componentId':'_~__lead_title'}}"
    ",{'id':'_~__lead_title','component':'Text','text':{'@path':'text'}}"
    ",{'id':'_~__calm','component':'Column','children':{'path':'/~/_calm','componentId':'_~__calm_t'}}"
    ",{'id':'_~__calm_t','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_~__boxes','component':'Column','children':{'path':'/~/_boxes','componentId':'_~__card'}}"
    ",{'id':'_~__card','component':'Card','juiTone':{'@path':'/~/_tone'},'child':'_~__in'}"
    ",{'id':'_~__heads','component':'Column','children':{'path':'/~/_heads','componentId':'_~__title'}}";

typedef struct blockpage_lead_sum {
    uint64_t total;
    bool all_read;
    bool unknown;
    uint8_t reserved[6];
} blockpage_lead_sum;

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

static uint64_t blockpage_lead_add(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

static void blockpage_lead_tally(const blockpage_block *block, blockpage_lead_sum *sum) {
    sum->total = 0;
    sum->all_read = block->source_count > 0;
    sum->unknown = false;
    for (uint32_t index = 0; index < block->source_count; index++) {
        const screenframe_source *source = &block->sources[index];
        screenframe_state state = frame_state(source);
        if (state == SCREENFRAME_FAILED || state == SCREENFRAME_DENIED) {
            sum->all_read = false;
            continue;
        }
        if (state != SCREENFRAME_ROWS) continue;
        sum->total = blockpage_lead_add(sum->total, (uint64_t)source->before);
        sum->total = blockpage_lead_add(sum->total, json_len(source->rows));
        sum->total = blockpage_lead_add(sum->total, (uint64_t)source->rest);
        if (source->cut && source->rest == 0) sum->unknown = true;
    }
}

static void blockpage_lead_line(blockpage_work *work, const blockpage_lead_sum *sum) {
    core_str_t noun = sum->total == 1 && !sum->unknown ? work->block->leads[0] : work->block->leads[1];
    core_buf_truncate(&work->text, 0);
    if (sum->unknown) core_buf_put_str(&work->text, core_str_from_cstr("More than "));
    core_buf_put_u64(&work->text, sum->total);
    core_buf_put_char(&work->text, ' ');
    blockpage_clean(&work->text, noun, BLOCKPAGE_TITLE_BYTES);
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
    blockpage_lead_tally(work->block, &sum);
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
