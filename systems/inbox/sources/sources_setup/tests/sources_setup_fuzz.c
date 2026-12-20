#include <stddef.h>
#include <stdint.h>

#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_bench sources_setup_fuzz_b;
static char sources_setup_fuzz_json[512];

static uint8_t sources_setup_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    uint8_t caller = (uint8_t)((sources_setup_fuzz_take(data, size, &pos) % 3U) + 1U);
    uint32_t person = sources_setup_fuzz_take(data, size, &pos) % 5U;
    uint16_t tool = (uint16_t)(1U + (sources_setup_fuzz_take(data, size, &pos) % 6U));
    size_t json_len = size > pos ? size - pos : 0U;
    if (json_len > sizeof sources_setup_fuzz_json - 1U) json_len = sizeof sources_setup_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = data[pos + index];
        sources_setup_fuzz_json[index] = (byte == 0U) ? ' ' : (char)byte;
    }
    sources_setup_fuzz_json[json_len] = '\0';
    if (!sources_setup_bench_open(&sources_setup_fuzz_b)) return 0;
    (void)sources_setup_bench_seed_owner(&sources_setup_fuzz_b, "owner-src@example.invalid");
    (void)sources_setup_bench_add_person(&sources_setup_fuzz_b, 1, "Owner", "owner-src@example.invalid");
    (void)sources_setup_bench_add_person(&sources_setup_fuzz_b, 2, "Staff", "staff-src@example.invalid");
    sources_setup_call_spec call = {.caller = caller, .person = person, .tool = tool,
                                    .args_json = sources_setup_fuzz_json};
    (void)sources_setup_bench_call(&sources_setup_fuzz_b, &call);
    return 0;
}
