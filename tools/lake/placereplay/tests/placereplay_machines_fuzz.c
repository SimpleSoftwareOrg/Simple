#include "tools/lake/placereplay/tests/read_kit.h"

static placereplay_machines g_machines;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_row(const placereplay_machine *row) {
    kit_require(row->name.len > 0 && row->name.len <= PLACEREPLAY_NAME_BYTES);
    kit_require(row->size.processor_milli > 0 && row->size.processor_milli <= DEMAND_LARGEST);
    kit_require(row->size.memory_kib > 0 && row->size.memory_kib <= DEMAND_LARGEST);
    kit_require(row->size.space_kib > 0 && row->size.space_kib <= DEMAND_LARGEST);
    kit_require(row->speed_milli > 0 && row->speed_milli <= DEMAND_LARGEST && row->held_s <= DEMAND_LARGEST);
}

static void check(core_str_t text) {
    if (placereplay_read_machines(text, &g_machines) != 0) return;
    kit_require(g_machines.count <= PLACEREPLAY_MACHINES);
    for (uint32_t index = 0; index < g_machines.count; index++) check_row(&g_machines.rows[index]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check((core_str_t){(const char *)data, size});
    check(kit_fuzz_text(KIT_MACHINES, data, size));
    return 0;
}
