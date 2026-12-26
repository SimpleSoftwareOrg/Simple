#include <string.h>

#include "tools/landaudit/tests/landaudit_kit.h"

static landaudit_state g_state;
static landaudit_kit_capture g_capture;
static landaudit_commit g_commit;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool drop_writer(void *context, const char *text, size_t length) {
    (void)context;
    (void)text;
    (void)length;
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    landaudit_out out = {&g_capture, drop_writer};
    char commit_hex[LANDAUDIT_HEX_ID + 1];
    landaudit_kit_fill_hex(commit_hex, '0', 1u);
    landaudit_reset(&g_state);
    landaudit_commit_input cinput = {input, commit_hex, &g_state.scratch_mark};
    (void)landaudit_parse_commit(&cinput, &g_commit);
    (void)landaudit_parse_old_times(&g_state, input);
    if (landaudit_parse_records(&g_state, input).fault == LANDAUDIT_FINE) {
        for (uint32_t index = 0u; index < g_state.record_count; index++) {
            g_state.records[index].contained = g_state.records[index].landing % 3u == 0u;
        }
        landaudit_drop_contained(&g_state);
        if (landaudit_kit_compare(&g_state)) {
            (void)landaudit_write_report(&g_state, &out);
            (void)landaudit_write_branch_list(&g_state, &out);
        }
    }
    return 0;
}
