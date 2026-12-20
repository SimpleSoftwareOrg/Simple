#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_fuzz_b;
static char inbox_setup_fuzz_json[512];

static uint8_t inbox_setup_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    uint8_t caller = (uint8_t)((inbox_setup_fuzz_take(data, size, &pos) % 3U) + 1U);
    uint32_t person = inbox_setup_fuzz_take(data, size, &pos) % 5U;
    uint16_t tool = (uint16_t)(10U + (inbox_setup_fuzz_take(data, size, &pos) % 9U));
    size_t json_len = size > pos ? size - pos : 0U;
    if (json_len > sizeof inbox_setup_fuzz_json - 1U) json_len = sizeof inbox_setup_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = data[pos + index];
        inbox_setup_fuzz_json[index] = (byte == 0U) ? ' ' : (char)byte;
    }
    inbox_setup_fuzz_json[json_len] = '\0';
    if (!inbox_setup_bench_open(&inbox_setup_fuzz_b)) return 0;
    (void)inbox_setup_bench_seed_owner(&inbox_setup_fuzz_b, "owner-fake@example.invalid");
    (void)inbox_setup_bench_add_person(&inbox_setup_fuzz_b, 1, "Owner", "owner-fake@example.invalid");
    (void)inbox_setup_bench_add_person(&inbox_setup_fuzz_b, 2, "Staff", "staff-fake@example.invalid");
    inbox_setup_msg_spec msg = {.channel = 1, .msg_tag = 0x21, .thread_tag = 0x31};
    inbox_setup_call_spec call = {.caller = caller, .person = person, .tool = tool,
                                  .args_json = inbox_setup_fuzz_json};
    (void)inbox_setup_bench_receive(&inbox_setup_fuzz_b, &msg);
    (void)inbox_setup_bench_call(&inbox_setup_fuzz_b, &call);
    return 0;
}
