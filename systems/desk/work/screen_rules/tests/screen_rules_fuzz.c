#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/screen_rules/screen_rules.h"

static work_screen_check screen_rules_fuzz_records[128];
static work_screen_checks_loaded screen_rules_fuzz_fixed;
static const uint8_t screen_rules_fuzz_frame_hash[FRAMECHECK_HASH_BYTES] = {0};

static void screen_rules_fuzz_records_load(const uint8_t *data, size_t size, uint16_t *count) {
    size_t usable = size;
    size_t bytes;
    if (usable > sizeof screen_rules_fuzz_records) usable = sizeof screen_rules_fuzz_records;
    memset(screen_rules_fuzz_records, 0, sizeof screen_rules_fuzz_records);
    bytes = usable - usable % WORK_SCREEN_CHECK_BYTES;
    if (bytes > 0u) memcpy(screen_rules_fuzz_records, data, bytes);
    *count = (uint16_t)(bytes / WORK_SCREEN_CHECK_BYTES);
}

static void screen_rules_fuzz_check_geometry(const work_screen_check *record, const framecheck_wanted *wanted) {
    if (wanted->request_num != 9u) abort();
    if (wanted->kind != record->kind) abort();
    if (wanted->tol_pct != record->tol_pct) abort();
    if (wanted->delta != record->delta) abort();
    if (wanted->left != record->left) abort();
    if (wanted->top != record->top) abort();
    if (wanted->width != record->width) abort();
    if (wanted->height != record->height) abort();
}

static void screen_rules_fuzz_check_hashes(const work_screen_check *record, const framecheck_wanted *wanted) {
    if (memcmp(wanted->ref_hash, record->ref_hash, FRAMECHECK_HASH_BYTES) != 0) abort();
    if (memcmp(wanted->frame_hash, screen_rules_fuzz_frame_hash, FRAMECHECK_HASH_BYTES) != 0) abort();
    for (uint16_t index = 0u; index < 5u; index++) {
        if (wanted->reserved[index] != 0u) abort();
    }
}

static void screen_rules_fuzz_order(uint16_t count, uint16_t step_index) {
    uint16_t position = 0u;
    uint16_t next_position = 0u;
    bool first_found = screen_rules_first(screen_rules_fuzz_records, count, step_index, &position);
    if (first_found && position >= count) abort();
    if (first_found && screen_rules_fuzz_records[position].step_index != step_index) abort();
    if (screen_rules_next(screen_rules_fuzz_records, count, position, &next_position)) {
        if (next_position >= count || next_position <= position) abort();
    }
}

static void screen_rules_fuzz_wanted(uint16_t count) {
    framecheck_wanted wanted;
    if (count == 0u) return;
    if (!screen_rules_wanted(&screen_rules_fuzz_records[0], screen_rules_fuzz_frame_hash, 9u, &wanted)) return;
    screen_rules_fuzz_check_geometry(&screen_rules_fuzz_records[0], &wanted);
    screen_rules_fuzz_check_hashes(&screen_rules_fuzz_records[0], &wanted);
}

static void screen_rules_fuzz_wanted_valid(void) {
    work_screen_check record;
    framecheck_wanted wanted;
    memset(&record, 0, sizeof record);
    record.kind = WORK_SCREEN_KIND_CROP;
    record.tol_pct = 5u;
    record.delta = 9u;
    record.left = 3u;
    record.top = 4u;
    record.width = 5u;
    record.height = 6u;
    memset(record.ref_hash, 0x5a, sizeof record.ref_hash);
    if (!screen_rules_wanted(&record, screen_rules_fuzz_frame_hash, 9u, &wanted)) abort();
    screen_rules_fuzz_check_geometry(&record, &wanted);
    screen_rules_fuzz_check_hashes(&record, &wanted);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t count = 0u;
    uint16_t step_index = 0u;
    bool valid;
    if (data == NULL) return 0;
    screen_rules_fuzz_records_load(data, size, &count);
    if (count > 0u) step_index = screen_rules_fuzz_records[0].step_index;
    screen_rules_fuzz_fixed.record_count = count;
    valid = screen_rules_valid(&screen_rules_fuzz_fixed, screen_rules_fuzz_records, count, 64u);
    if (valid && count == 0u) abort();
    screen_rules_fuzz_order(count, step_index);
    screen_rules_fuzz_wanted(count);
    screen_rules_fuzz_wanted_valid();
    return 0;
}
