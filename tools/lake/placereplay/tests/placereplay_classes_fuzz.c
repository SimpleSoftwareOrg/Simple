#include "tools/lake/placereplay/tests/read_kit.h"

static placereplay_classes g_classes;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_row(const placereplay_class *row) {
    kit_require(row->name.len > 0 && row->name.len <= PLACEREPLAY_NAME_BYTES);
    kit_require(row->first.memory_kib <= DEMAND_LARGEST && row->first.space_kib <= DEMAND_LARGEST);
    kit_require(row->first.safe_memory_kib <= DEMAND_LARGEST && row->first.safe_space_kib <= DEMAND_LARGEST);
}

static void check(core_str_t text) {
    if (placereplay_read_classes(text, &g_classes) != 0) return;
    kit_require(g_classes.count <= PLACEREPLAY_CLASSES);
    for (uint32_t index = 0; index < g_classes.count; index++) check_row(&g_classes.rows[index]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check((core_str_t){(const char *)data, size});
    check(kit_fuzz_text(KIT_CLASSES, data, size));
    return 0;
}
