#include "tools/lake/sessionplay/sessionplay.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"

enum { MACHINE_FIELDS = 8, PROFILE_FIELDS = 19, FIELDS_MOST = PROFILE_FIELDS, MILLI = 1000 };

typedef struct sessionplay_form {
    const char *header;
    uint32_t fields;
    uint32_t rows;
    bool (*take)(void *into, const core_str_t *fields);
} sessionplay_form;

static bool take_until(core_str_t *rest, const char *mark, core_str_t *part) {
    return core_str_split_once(*rest, core_str_from_cstr(mark), part, rest);
}

static bool split_fields(core_str_t line, core_str_t *fields, uint32_t count) {
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!take_until(&line, "\t", &fields[index])) return false;
    }
    fields[count - 1u] = line;
    return true;
}

static uint32_t read_rows(core_str_t rest, const sessionplay_form *form, void *into) {
    core_str_t fields[FIELDS_MOST];
    core_str_t line;
    uint32_t number = 1;
    if (!take_until(&rest, "\n", &line) || !core_str_eq(line, core_str_from_cstr(form->header))) return number;
    while (rest.len > 0) {
        number++;
        if (number > form->rows + 1u || !take_until(&rest, "\n", &line)) return number;
        if (!split_fields(line, fields, form->fields) || !form->take(into, fields)) return number;
    }
    return 0;
}

static bool parse_bounded(core_str_t field, uint64_t least, uint64_t most, uint32_t *out) {
    uint64_t value = 0;
    if (field.len == 0 || (field.len > 1 && field.ptr[0] == '0')) return false;
    if (!core_parse_u64(field, &value) || value < least || value > most) return false;
    *out = value & UINT32_MAX;
    return true;
}

static bool parse_optional(core_str_t field, uint32_t *out) {
    if (field.len == 0) {
        *out = 0;
        return true;
    }
    return parse_bounded(field, 0, DEMAND_LARGEST, out);
}

static bool is_name(core_str_t field) {
    if (field.len == 0 || field.len > SESSIONPLAY_NAME_BYTES) return false;
    for (size_t index = 0; index < field.len; index++) {
        if (field.ptr[index] <= ' ' || field.ptr[index] > '~') return false;
    }
    return true;
}

static bool machine_name_free(const sessionplay_machines *machines, core_str_t name) {
    for (uint32_t index = 0; index < machines->count; index++) {
        if (core_str_eq(machines->rows[index].name, name)) return false;
    }
    return true;
}

static bool profile_name_free(const sessionplay_profiles *profiles, core_str_t name) {
    for (uint32_t index = 0; index < profiles->count; index++) {
        if (core_str_eq(profiles->rows[index].name, name)) return false;
    }
    return true;
}

static bool parse_machine_size(const core_str_t *fields, demand_claim *size) {
    if (!parse_bounded(fields[1], PLACESIM_CORES_LEAST_MILLI, DEMAND_LARGEST, &size->processor_milli)) return false;
    if (!parse_bounded(fields[3], 1, DEMAND_LARGEST, &size->memory_kib)) return false;
    if (!parse_bounded(fields[4], 1, DEMAND_LARGEST, &size->space_kib)) return false;
    return parse_optional(fields[5], &size->disk_operations_per_s) && parse_optional(fields[6], &size->network_kib_per_s);
}

static bool take_machine(void *into, const core_str_t *fields) {
    sessionplay_machines *machines = into;
    sessionplay_machine *row = &machines->rows[machines->count];
    demand_claim size = {0};
    uint32_t speed = 0;
    uint32_t held = 0;
    if (!is_name(fields[0]) || !machine_name_free(machines, fields[0])) return false;
    if (!parse_machine_size(fields, &size)) return false;
    if (!parse_bounded(fields[2], PLACESIM_SPEED_LEAST_MILLI, PLACESIM_SPEED_MOST_MILLI, &speed)) return false;
    if (!parse_bounded(fields[7], 0, DEMAND_LARGEST, &held)) return false;
    row->name = fields[0];
    row->machine = (placesim_machine){.size = size, .speed_milli = speed, .held_s = held};
    machines->count++;
    return true;
}

static bool take_profile_head(const core_str_t *fields, sessionplay_profile *row) {
    row->name = fields[0];
    if (!parse_bounded(fields[1], 1, SESSIONPLAY_WINDOW_MAX_S, &row->window_s)) return false;
    if (!parse_bounded(fields[2], 0, ACCOUNTROOM_WHOLE_PPM, &row->left_ppm)) return false;
    if (!parse_bounded(fields[3], 0, ACCOUNTROOM_WHOLE_PPM, &row->fresh_ppm)) return false;
    if (!parse_bounded(fields[4], 0, ACCOUNTROOM_HOUR_MOST_PPM, &row->hour_ppm)) return false;
    if (!parse_bounded(fields[5], 0, ACCOUNTROOM_KINDS - 1u, &row->kind)) return false;
    if (!parse_bounded(fields[6], 1, SESSIONPLAY_RUN_MAX_MS, &row->rest_ms)) return false;
    if (!parse_bounded(fields[7], 0, DEMAND_LARGEST, &row->rest_cpu_milli)) return false;
    if (!parse_bounded(fields[8], 1, DEMAND_LARGEST, &row->rest_memory_kib)) return false;
    return parse_bounded(fields[9], 0, DEMAND_LARGEST, &row->rest_space_kib);
}

static bool cpu_fits_u32(uint32_t run_ms, uint32_t cpu_milli) {
    return (uint64_t)run_ms * cpu_milli / MILLI <= DEMAND_LARGEST;
}

static bool take_profile_builds(const core_str_t *fields, sessionplay_profile *row) {
    uint32_t build_min = 0;
    if (!parse_bounded(fields[14], 0, SESSIONPLAY_MAX_BUILDS, &row->build_count)) return false;
    build_min = row->build_count > 0 ? 1u : 0u;
    if (!parse_bounded(fields[15], build_min, SESSIONPLAY_RUN_MAX_MS, &row->build_ms)) return false;
    if (!parse_bounded(fields[16], 0, DEMAND_LARGEST, &row->build_cpu_milli)) return false;
    if (!parse_bounded(fields[17], 0, DEMAND_LARGEST, &row->build_memory_kib)) return false;
    if (!parse_bounded(fields[18], 0, DEMAND_LARGEST, &row->build_space_kib)) return false;
    return cpu_fits_u32(row->rest_ms, row->rest_cpu_milli) && cpu_fits_u32(row->build_ms, row->build_cpu_milli);
}

static bool take_profile_tail(const core_str_t *fields, sessionplay_profile *row) {
    if (!parse_bounded(fields[10], 0, DEMAND_LARGEST, &row->safe_peak_kib)) return false;
    if (!parse_bounded(fields[11], 0, DEMAND_LARGEST, &row->peak_kib)) return false;
    if (!parse_bounded(fields[12], 0, SESSIONPLAY_MAX_PEAKS, &row->peak_count)) return false;
    if (!parse_bounded(fields[13], 0, SESSIONPLAY_RUN_MAX_MS, &row->peak_ms)) return false;
    return take_profile_builds(fields, row);
}

static bool take_profile(void *into, const core_str_t *fields) {
    sessionplay_profiles *profiles = into;
    sessionplay_profile *row = &profiles->rows[profiles->count];
    if (!is_name(fields[0]) || !profile_name_free(profiles, fields[0])) return false;
    if (!take_profile_head(fields, row) || !take_profile_tail(fields, row)) return false;
    profiles->count++;
    return true;
}

uint32_t sessionplay_read_machines(core_str_t text, sessionplay_machines *machines) {
    static const sessionplay_form form = {"name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s",
                                          MACHINE_FIELDS, SESSIONPLAY_MACHINES, take_machine};
    machines->count = 0;
    return read_rows(text, &form, machines);
}

uint32_t sessionplay_read_profiles(core_str_t text, sessionplay_profiles *profiles) {
    static const sessionplay_form form = {
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib",
        PROFILE_FIELDS, SESSIONPLAY_ACCOUNTS, take_profile};
    profiles->count = 0;
    return read_rows(text, &form, profiles);
}
