#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

static evgraft_kit_buf fuzz_buf;
static evgraft_twin_data fuzz_twin;

static void fuzz_mutate_counts(uint8_t sel, uint8_t val) {
    if (sel == 0) {
        fuzz_twin.kiosk.subsystem_count = val;
        if (val > 1) fuzz_twin.kiosk.subsystems = NULL;
    } else if (sel == 1) {
        fuzz_twin.desk_catalog.entry_count = val;
        if (val > 4) fuzz_twin.desk_catalog.entries = NULL;
    } else if (sel == 2) {
        fuzz_twin.ask_entry.field_count = val;
        if (val > 2) fuzz_twin.ask_entry.fields = NULL;
    } else if (sel == 3) {
        fuzz_twin.ask_fields[0].offset = val;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    evgraft_report report;
    evgraft_drop_report dreport;
    evgraft_args args;
    evgraft_range range = {.base = &fuzz_twin, .bytes = sizeof fuzz_twin};
    evgraft_rc res;
    evgraft_twin_copy(&fuzz_twin);
    if (size >= 2) fuzz_mutate_counts((uint8_t)(data[0] % 4), data[1]);
    if (size >= 3 && (data[2] & 1) != 0) fuzz_twin.kiosk_instances[0].state = fuzz_buf.state;
    evgraft_kit_fill(&fuzz_buf);
    args = (evgraft_args){.foreign = &fuzz_twin.kiosk, .apps = evgraft_app_systems, .app_count = 2,
                          .table_mem = fuzz_buf.table, .table_bytes = sizeof fuzz_buf.table,
                          .state_mem = fuzz_buf.state, .state_bytes = sizeof fuzz_buf.state};
    res = evgraft_graft(&fuzz_buf.system, &args, &report);
    if (res != EVGRAFT_OK) {
        if (!evgraft_kit_untouched(&fuzz_buf)) __builtin_trap();
        return 0;
    }
    if (evgraft_drop(&fuzz_buf.system, &range, &dreport) != EVGRAFT_OK) __builtin_trap();
    return 0;
}
