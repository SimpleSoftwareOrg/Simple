#include "lib/view/blockpage/lead/blockpage_lead.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screenframe/screenframe_put.h"

uint64_t blockpage_lead_add(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

void blockpage_lead_tally(const screenframe_source *sources, uint32_t count, blockpage_lead_sum *sum) {
    sum->total = 0;
    sum->all_read = count > 0 && sources != NULL;
    sum->unknown = false;
    if (sources == NULL) return;
    for (uint32_t index = 0; index < count; index++) {
        const screenframe_source *source = &sources[index];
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

void blockpage_lead_words(core_buf_t *out, const core_str_t leads[2], const blockpage_lead_sum *sum, size_t limit) {
    core_str_t noun = sum->total == 1 && !sum->unknown ? leads[0] : leads[1];
    core_buf_truncate(out, 0);
    if (sum->unknown) core_buf_put_str(out, core_str_from_cstr("More than "));
    core_buf_put_u64(out, sum->total);
    core_buf_put_char(out, ' ');
    blockpage_clean(out, noun, limit);
}
