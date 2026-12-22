#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/run_rules/run_rules.h"

enum {
    RUN_RULES_FUZZ_STEPS = 65,
    RUN_RULES_FUZZ_MODS = 65,
    RUN_RULES_FUZZ_PLAYBOOK_BUFFER = 48 + 7680,
    RUN_RULES_FUZZ_MODS_BUFFER = 40 + 64
};

static work_step run_rules_fuzz_steps[RUN_RULES_FUZZ_STEPS];
static uint8_t run_rules_fuzz_mods[RUN_RULES_FUZZ_MODS];
static unsigned char run_rules_fuzz_playbook[RUN_RULES_FUZZ_PLAYBOOK_BUFFER];
static unsigned char run_rules_fuzz_mod_buffer[RUN_RULES_FUZZ_MODS_BUFFER];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void run_rules_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint16_t run_rules_fuzz_count(const uint8_t *data, size_t size) {
    if (size == 0u) return 0u;
    return (uint16_t)(data[0] % 66u);
}

static void run_rules_fuzz_load_steps(const uint8_t *data, size_t size) {
    size_t bytes = size;
    if (bytes > sizeof run_rules_fuzz_steps) bytes = sizeof run_rules_fuzz_steps;
    memset(run_rules_fuzz_steps, 0, sizeof run_rules_fuzz_steps);
    if (bytes > 0u) memcpy(run_rules_fuzz_steps, data, bytes);
}

static void run_rules_fuzz_load_mods(const uint8_t *data, size_t size) {
    memset(run_rules_fuzz_mods, 0, sizeof run_rules_fuzz_mods);
    for (size_t index = 0u; index < sizeof run_rules_fuzz_mods; index++) {
        if (index < size) run_rules_fuzz_mods[index] = data[size - 1u - index];
    }
}

static void run_rules_fuzz_make_header(work_playbook_loaded *header, uint16_t count) {
    memset(header, 0, sizeof *header);
    memset(header->playbook_hash, 0x5au, sizeof header->playbook_hash);
    header->wait_budget_ticks = 4294967295u;
    header->step_cap = 64u;
    header->step_count = count;
    header->gate_step = count == 0u ? 0u : (uint16_t)(count - 1u);
}

static void run_rules_fuzz_check_packed_steps(uint16_t count, uint32_t packed) {
    work_playbook_loaded unpacked;
    uint32_t tail_bytes;
    run_rules_fuzz_require(packed <= 48u + 7680u);
    run_rules_fuzz_require(packed <= sizeof run_rules_fuzz_playbook);
    tail_bytes = packed - 48u;
    memcpy(&unpacked, run_rules_fuzz_playbook, sizeof unpacked);
    run_rules_fuzz_require(run_playbook_header_ok(&unpacked, tail_bytes));
    run_rules_fuzz_require(run_tail_steps_ok(run_rules_fuzz_playbook + 48u, tail_bytes, count));
    run_rules_fuzz_require(memcmp(run_rules_fuzz_playbook + 48u, run_rules_fuzz_steps, tail_bytes) == 0);
}

static void run_rules_fuzz_steps_property(uint16_t count) {
    work_playbook_loaded header;
    bool steps_ok = run_steps_array_ok(run_rules_fuzz_steps, count);
    uint32_t packed;
    run_rules_fuzz_make_header(&header, count);
    if (!steps_ok) {
        packed = run_pack_playbook(&header, run_rules_fuzz_steps, run_rules_fuzz_playbook,
                                   sizeof run_rules_fuzz_playbook);
        run_rules_fuzz_require(packed == 0u);
        return;
    }
    run_rules_fuzz_require(run_playbook_header_ok(&header, (uint32_t)count * 120u));
    packed = run_pack_playbook(&header, run_rules_fuzz_steps, run_rules_fuzz_playbook,
                               sizeof run_rules_fuzz_playbook);
    run_rules_fuzz_require(packed == 48u + (uint32_t)count * 120u);
    run_rules_fuzz_check_packed_steps(count, packed);
}

static void run_rules_fuzz_check_packed_mods(uint16_t count) {
    work_playbook_mods_set unpacked;
    run_rules_fuzz_require(count >= 1u);
    run_rules_fuzz_require(count <= 64u);
    memcpy(&unpacked, run_rules_fuzz_mod_buffer, sizeof unpacked);
    run_rules_fuzz_require(unpacked.step_count == count);
    run_rules_fuzz_require(run_mods_entries_ok(run_rules_fuzz_steps, run_rules_fuzz_mod_buffer + 40u, count));
    run_rules_fuzz_require(memcmp(run_rules_fuzz_mod_buffer + 40u, run_rules_fuzz_mods, count) == 0);
}

static void run_rules_fuzz_mods_property(uint16_t count) {
    work_playbook_mods_set header;
    bool count_ok = count >= 1u && count <= 64u;
    bool entries_ok = run_mods_entries_ok(run_rules_fuzz_steps, run_rules_fuzz_mods, count);
    uint32_t packed;
    memset(&header, 0, sizeof header);
    memset(header.playbook_hash, 0x5au, sizeof header.playbook_hash);
    header.step_count = count;
    packed = run_pack_playbook_mods(&header, run_rules_fuzz_mods, run_rules_fuzz_mod_buffer,
                                    sizeof run_rules_fuzz_mod_buffer);
    if (!count_ok) {
        run_rules_fuzz_require(packed == 0u);
        return;
    }
    if (entries_ok) {
        run_rules_fuzz_require(packed == 40u + (uint32_t)count);
        run_rules_fuzz_require(packed - 40u <= 64u);
        run_rules_fuzz_check_packed_mods(count);
        return;
    }
    run_rules_fuzz_require(packed == 0u || packed == 40u + (uint32_t)count);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t count;
    if (data == NULL) return 0;
    count = run_rules_fuzz_count(data, size);
    run_rules_fuzz_load_steps(data, size);
    run_rules_fuzz_load_mods(data, size);
    run_rules_fuzz_steps_property(count);
    run_rules_fuzz_mods_property(count);
    return 0;
}
