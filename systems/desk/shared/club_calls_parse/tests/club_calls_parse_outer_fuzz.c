#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/str.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"

static _Alignas(8) unsigned char ccp_test_outer_fuzz_room[32768];
static club_calls_outer_out ccp_test_outer_fuzz_out;

static void ccp_test_outer_fuzz_check(const club_calls_outer_out *outer) {
    if (outer->text.len > 16384u) abort();
    if (outer->is_error > 1u || outer->rpc_error > 1u) abort();
    if (outer->err_code > 9u) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t body_len = size > 65536u ? 65536u : size;
    core_str_t body = {(const char *)data, body_len};
    if (club_calls_json_parse_outer(body, ccp_test_outer_fuzz_room, sizeof ccp_test_outer_fuzz_room,
                                    &ccp_test_outer_fuzz_out)) {
        ccp_test_outer_fuzz_check(&ccp_test_outer_fuzz_out);
    }
    return 0;
}
