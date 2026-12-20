#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_fuzz_b;
static char inbox_ask_fuzz_json[512];

static uint8_t inbox_ask_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    uint8_t caller = (uint8_t)((inbox_ask_fuzz_take(data, size, &pos) % 3U) + 1U);
    uint32_t person = inbox_ask_fuzz_take(data, size, &pos) % 5U;
    uint16_t tool = inbox_ask_fuzz_take(data, size, &pos) % 13U;
    uint8_t thread_id[MAIL_ID_BYTES];
    size_t json_len = size > pos ? size - pos : 0U;
    if (json_len > sizeof inbox_ask_fuzz_json - 1U) json_len = sizeof inbox_ask_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = data[pos + index];
        inbox_ask_fuzz_json[index] = (byte == 0U) ? ' ' : (char)byte;
    }
    inbox_ask_fuzz_json[json_len] = '\0';
    if (!inbox_ask_bench_open(&inbox_ask_fuzz_b)) return 0;
    (void)inbox_ask_bench_seed_owner(&inbox_ask_fuzz_b, "owner-fake@example.invalid");
    (void)inbox_ask_bench_add_person(&inbox_ask_fuzz_b, 1, "Owner", "owner-fake@example.invalid");
    (void)inbox_ask_bench_add_person(&inbox_ask_fuzz_b, 2, "Staff", "staff-fake@example.invalid");
    (void)inbox_ask_bench_add_person(&inbox_ask_fuzz_b, 3, "Resp", "resp-fake@example.invalid");
    (void)inbox_ask_bench_receive(&inbox_ask_fuzz_b, 1, 0x21, thread_id);
    (void)inbox_ask_bench_grant(&inbox_ask_fuzz_b, 3, thread_id, 1);
    (void)inbox_ask_bench_call(caller, person, tool, inbox_ask_fuzz_json);
    return 0;
}
