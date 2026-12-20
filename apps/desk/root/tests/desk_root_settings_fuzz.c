#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

static desk_ctl_parsed desk_cfg_fuzz_parsed;
static desk_ctl_parse_err desk_cfg_fuzz_err;
static playbook_t desk_cfg_fuzz_pb;
static uint8_t desk_cfg_fuzz_hash[WORK_HASH_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    core_str_t verifier = core_str_from_cstr("DESK_VERIFIER_KEY");
    (void)desk_ctl_parse_settings(text, verifier, &desk_cfg_fuzz_parsed, &desk_cfg_fuzz_err);
    if (size >= WORK_HASH_BYTES) {
        desk_pb_input pb_in;
        memcpy(desk_cfg_fuzz_hash, data, WORK_HASH_BYTES);
        pb_in = (desk_pb_input){
            .text = {(const char *)(data + WORK_HASH_BYTES), size - WORK_HASH_BYTES},
            .expected_hash = desk_cfg_fuzz_hash,
            .scratch = &desk_cfg_fuzz_pb,
        };
        (void)desk_pb_convert_file(&pb_in, &desk_cfg_fuzz_parsed, &desk_cfg_fuzz_err);
        (void)desk_pb_parse_readback_file(pb_in.text, desk_cfg_fuzz_hash,
                                          &desk_cfg_fuzz_parsed, &desk_cfg_fuzz_err);
    }
    return 0;
}
