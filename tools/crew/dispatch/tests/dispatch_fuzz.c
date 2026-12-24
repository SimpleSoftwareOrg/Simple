#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/crew/dispatch/tests/dispatch_kit.h"

enum { TEXT_BYTES = 65536 };

static dispatch_day g_day;
static dispatch_count g_count;
static char g_text[TEXT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static core_str_t text_of(const uint8_t *data, size_t size) {
    static const char *const words[] = {"\t", "\n", "0", "7", "run\t", "check\t", "landing\t", "place\t", "done\t", "lost\t", "coder\t", "none\t",
                                        "yes\t", "no\t", "nothing\t", "money\t", "own\n", "wake\n", "run\tdone\t7\tcoder\tno\tnothing\tnext_step\n",
                                        "landing\tdone\t7\tcoder\tno\tnothing\town\n"};
    enum { WORDS = sizeof words / sizeof words[0] };
    core_buf_t text;
    dispatch_kit_require(core_buf_init(&text, g_text, sizeof g_text));
    core_buf_put_str(&text, core_str_from_cstr("day\t2026-12-02\t"));
    core_buf_put_str(&text, core_str_from_cstr(size % 2 == 0 ? "whole\t" : "part\t"));
    core_buf_put_u64(&text, size > 0 ? data[0] % 8u : 0);
    core_buf_put_str(&text, core_str_from_cstr("\nwhat\tstate\titem\tjob\topen\ttouches\tdid\n"));
    for (size_t index = 1; index < size; index++) {
        if (data[index] < WORDS) core_buf_put_str(&text, core_str_from_cstr(words[data[index]]));
        if (data[index] >= WORDS) core_buf_put(&text, &data[index], 1);
    }
    return core_buf_str(&text);
}

static void check_row(const dispatch_case *row) {
    dispatch_kit_require(row->event.what >= DISPATCHRULE_RUN && row->event.what <= DISPATCHRULE_OTHER);
    dispatch_kit_require(row->event.state >= DISPATCHRULE_DONE && row->event.state <= DISPATCHRULE_LOST_AGAIN);
    dispatch_kit_require(row->event.touches >= DISPATCHRULE_TOUCHES_NOTHING && row->event.touches <= DISPATCHRULE_TOUCHES_OUTSIDE);
    dispatch_kit_require(row->event.job <= CREWROLE_JOBS && row->did <= DISPATCHRULE_LEAD);
}

static void check_count(void) {
    uint64_t decided = 0;
    for (uint32_t rule = 1; rule <= DISPATCHRULE_RULES_MOST; rule++) {
        const dispatch_score *score = &g_count.rules[rule - 1u];
        dispatch_kit_require(score->cases == (g_day.whole ? score->same + score->different : 0));
        dispatch_kit_require(!dispatch_ready(&g_count, rule));
        decided += score->same + score->different;
    }
    dispatch_kit_require(decided <= g_count.by_rule && g_count.by_rule <= g_count.events && g_count.events == g_day.count);
}

static void check(core_str_t text) {
    const dispatchrule_table *table = dispatchrule_first_table();
    dispatch_out out = dispatch_kit_out(0);
    if (dispatch_read(text, &g_day) != 0) return;
    memset(&g_count, 0, sizeof g_count);
    for (uint32_t index = 0; index < g_day.count; index++) check_row(&g_day.rows[index]);
    dispatch_kit_require(dispatch_add(&g_count, table, &g_day));
    dispatch_kit_require(!dispatch_add(&g_count, table, &g_day));
    check_count();
    if (g_day.count < DISPATCH_KIT_EVENTS) dispatch_kit_require(dispatch_write_differences(table, &g_day, &out));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check((core_str_t){(const char *)data, size});
    check(text_of(data, size));
    return 0;
}
