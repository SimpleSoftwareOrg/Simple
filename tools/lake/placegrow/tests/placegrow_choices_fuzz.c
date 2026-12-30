#include "tools/lake/placegrow/tests/placegrow_kit.h"

static const char fuzz_base_text[] =
    "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
    "alpha\t8000\t1000\t4000000\t8000000\t\t\t60\n";

static placegrow_choices fuzz_choices;
static bool fuzz_ready;
static placereplay_machines *fuzz_base;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_machine(const placereplay_machine *row) {
    placegrow_kit_require(row->name.len > 0 && row->name.len <= PLACEREPLAY_NAME_BYTES);
    placegrow_kit_require(row->size.processor_milli > 0 && row->size.processor_milli <= DEMAND_LARGEST);
    placegrow_kit_require(row->size.memory_kib > 0 && row->size.memory_kib <= DEMAND_LARGEST);
    placegrow_kit_require(row->size.space_kib > 0 && row->size.space_kib <= DEMAND_LARGEST);
    placegrow_kit_require(row->speed_milli > 0 && row->speed_milli <= DEMAND_LARGEST);
    placegrow_kit_require(row->held_s <= DEMAND_LARGEST);
}

static void check_accepted(void) {
    placegrow_kit_require(fuzz_choices.choice_count <= PLACEGROW_CHOICES);
    placegrow_kit_require(fuzz_choices.change_count <= PLACEGROW_CHANGES);
    for (uint32_t index = 0; index < fuzz_choices.choice_count; index++) {
        const placereplay_machines *built = &fuzz_choices.built[index];
        placegrow_kit_require(fuzz_choices.names[index].len > 0 && fuzz_choices.names[index].len <= PLACEREPLAY_NAME_BYTES);
        placegrow_kit_require(!core_str_eq(fuzz_choices.names[index], core_str_from_cstr("today")));
        placegrow_kit_require(built->count <= PLACEREPLAY_MACHINES);
        for (uint32_t row = 0; row < built->count; row++) check_machine(&built->rows[row]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    if (!fuzz_ready) {
        fuzz_base = placegrow_kit_machines(fuzz_base_text);
        fuzz_ready = true;
    }
    if (placegrow_read_choices(text, fuzz_base, &fuzz_choices) == 0) check_accepted();
    return 0;
}
