#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "tools/lake/sessionplay/sessionplay.h"

static sessionplay_machines g_machines;
static sessionplay_profiles g_profiles;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_machines(void) {
    for (uint32_t index = 0; index < g_machines.count; index++) {
        const placesim_machine *row = &g_machines.rows[index].machine;
        if (row->size.processor_milli < PLACESIM_CORES_LEAST_MILLI) abort();
        if (row->speed_milli < PLACESIM_SPEED_LEAST_MILLI || row->speed_milli > PLACESIM_SPEED_MOST_MILLI) abort();
    }
}

static void check_profiles(void) {
    for (uint32_t index = 0; index < g_profiles.count; index++) {
        const sessionplay_profile *row = &g_profiles.rows[index];
        if (row->window_s == 0 || row->window_s > SESSIONPLAY_WINDOW_MAX_S) abort();
        if (row->left_ppm > ACCOUNTROOM_WHOLE_PPM || row->fresh_ppm > ACCOUNTROOM_WHOLE_PPM) abort();
        if (row->kind >= ACCOUNTROOM_KINDS || row->peak_count > SESSIONPLAY_MAX_PEAKS) abort();
        if (row->build_count > SESSIONPLAY_MAX_BUILDS) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    if (sessionplay_read_machines(text, &g_machines) == 0) check_machines();
    if (sessionplay_read_profiles(text, &g_profiles) == 0) check_profiles();
    return 0;
}
