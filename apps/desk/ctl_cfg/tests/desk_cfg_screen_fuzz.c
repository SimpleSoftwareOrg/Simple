#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "lib/fmt/sha256/sha256.h"

static playbook_t desk_cfg_fuzz_book;
static desk_ctl_parsed desk_cfg_fuzz_parsed;
static desk_ctl_parse_err desk_cfg_fuzz_err;
static char desk_cfg_fuzz_text[PLAYBOOK_FILE_MAX];
static unsigned char desk_cfg_fuzz_payload[WORK_SCREEN_CHECKS_LOADED_BYTES +
                                            WORK_SCREEN_CHECKS_MAX * WORK_SCREEN_CHECK_BYTES];
static unsigned char desk_cfg_fuzz_control_payload[WORK_CONTROL_CHECKS_LOADED_BYTES +
                                                   WORK_CONTROL_CHECKS_MAX * WORK_CONTROL_CHECK_BYTES];

static void desk_cfg_fuzz_check_records(void) {
    uint16_t count = desk_cfg_fuzz_parsed.screen_checks_hdr.record_count;
    uint32_t length;
    if (count == 0u) return;
    if (count > WORK_SCREEN_CHECKS_MAX) abort();
    length = WORK_SCREEN_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_SCREEN_CHECK_BYTES;
    memcpy(desk_cfg_fuzz_payload, &desk_cfg_fuzz_parsed.screen_checks_hdr,
           sizeof desk_cfg_fuzz_parsed.screen_checks_hdr);
    memcpy(desk_cfg_fuzz_payload + WORK_SCREEN_CHECKS_LOADED_BYTES,
           desk_cfg_fuzz_parsed.screen_checks,
           (size_t)count * sizeof(work_screen_check));
    if (!work_screen_checks_valid(desk_cfg_fuzz_payload, length)) abort();
}

static void desk_cfg_fuzz_check_control_records(void) {
    uint16_t count = desk_cfg_fuzz_parsed.control_checks_hdr.record_count;
    uint32_t length;
    if (count == 0u) return;
    if (count > WORK_CONTROL_CHECKS_MAX) abort();
    length = WORK_CONTROL_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_CONTROL_CHECK_BYTES;
    memcpy(desk_cfg_fuzz_control_payload, &desk_cfg_fuzz_parsed.control_checks_hdr,
           sizeof desk_cfg_fuzz_parsed.control_checks_hdr);
    memcpy(desk_cfg_fuzz_control_payload + WORK_CONTROL_CHECKS_LOADED_BYTES,
           desk_cfg_fuzz_parsed.control_checks,
           (size_t)count * sizeof(work_control_check));
    if (!work_control_checks_valid(desk_cfg_fuzz_control_payload, length)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size > sizeof desk_cfg_fuzz_text ? sizeof desk_cfg_fuzz_text : size;
    uint8_t digest[WORK_HASH_BYTES];
    core_str_t text;
    desk_pb_input input;
    if (length > 0u) memcpy(desk_cfg_fuzz_text, data, length);
    text = (core_str_t){desk_cfg_fuzz_text, length};
    if (!sha256_of(text.ptr, length, digest)) return 0;
    input = (desk_pb_input){.text = text, .expected_hash = digest, .scratch = &desk_cfg_fuzz_book};
    if (desk_pb_convert_file(&input, &desk_cfg_fuzz_parsed, &desk_cfg_fuzz_err)) {
        desk_cfg_fuzz_check_records();
        desk_cfg_fuzz_check_control_records();
    }
    return 0;
}
