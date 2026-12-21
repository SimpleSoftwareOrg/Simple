#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_fuzz_bench;
static char mail_link_fuzz_json[512];

static uint8_t mail_link_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    uint8_t caller = (uint8_t)((mail_link_fuzz_take(data, size, &pos) % 3U) + 1U);
    uint32_t person = mail_link_fuzz_take(data, size, &pos) % 5U;
    uint16_t tool = (uint16_t)(16U + (mail_link_fuzz_take(data, size, &pos) % 4U));
    size_t json_len = size > pos ? size - pos : 0U;
    if (json_len > sizeof mail_link_fuzz_json - 1U) json_len = sizeof mail_link_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = data[pos + index];
        mail_link_fuzz_json[index] = (byte == 0U) ? ' ' : (char)byte;
    }
    mail_link_fuzz_json[json_len] = '\0';
    if (!mail_link_bench_open(&mail_link_fuzz_bench)) return 0;
    (void)mail_link_bench_seed_owner(&mail_link_fuzz_bench, "owner-fake@example.invalid");
    (void)mail_link_bench_add_person(&mail_link_fuzz_bench, 1, "Owner", "owner-fake@example.invalid");
    (void)mail_link_bench_add_person(&mail_link_fuzz_bench, 2, "Guest", "guest-fake@example.invalid");
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x21, .thread_tag = 0x31};
    mail_link_call_spec call = {.caller = caller, .person = person, .tool = tool,
                                .args_json = mail_link_fuzz_json};
    (void)mail_link_bench_receive(&mail_link_fuzz_bench, &msg);
    (void)mail_link_bench_call(&mail_link_fuzz_bench, &call);
    return 0;
}
