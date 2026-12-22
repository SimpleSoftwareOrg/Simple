#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

typedef struct inbox_setup_audit_fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t pos;
} inbox_setup_audit_fuzz_input;

typedef struct inbox_setup_audit_fuzz_case {
    uint16_t tool;
    uint8_t reserved[6];
    const char *args_json;
} inbox_setup_audit_fuzz_case;

static inbox_setup_bench inbox_setup_audit_fuzz_bench;
static char inbox_setup_audit_fuzz_json[512];

static const inbox_setup_audit_fuzz_case inbox_setup_audit_fuzz_cases[] = {
    {.tool = 11U, .args_json = "{}"},
    {.tool = 11U, .args_json = "{\"channel\":0}"},
    {.tool = 11U, .args_json = "{\"channel\":17}"},
    {.tool = 11U, .args_json = "{\"channel\":\"1\"}"},
    {.tool = 11U, .args_json = "{\"channel\":1,\"channel\":2}"},
    {.tool = 11U, .args_json = "{\"bogus\":1}"},
    {.tool = 11U, .args_json = "{\"channel\":16}"},
    {.tool = 12U, .args_json = "{}"},
    {.tool = 12U, .args_json = "{\"person\":2}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"thread_id\":\"11111111111111111111111111111111\"}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"thread_id\":\"33333333333333333333333333333333\"}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":0}"},
    {.tool = 12U, .args_json = "{\"person\":3}"},
    {.tool = 12U, .args_json = "{\"person\":99}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"thread_id\":7}"},
    {.tool = 12U, .args_json = "{\"person\":\"2\"}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":\"0\"}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":1769939999}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":1801476001}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":1801476000}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":1769940000}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"person\":2}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"end_utc\":0,\"end_utc\":0}"},
    {.tool = 12U, .args_json = "{\"person\":0}"},
    {.tool = 12U, .args_json = "{\"person\":4294967296}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"thread_id\":\"00000000000000000000000000000000\"}"},
    {.tool = 12U, .args_json = "{\"person\":2,\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}"},
    {.tool = 13U, .args_json = "{}"},
    {.tool = 13U, .args_json = "{\"person\":2}"},
    {.tool = 13U, .args_json = "{\"person\":2,\"thread_id\":\"11111111111111111111111111111111\"}"},
    {.tool = 13U, .args_json = "{\"person\":\"2\"}"},
    {.tool = 13U, .args_json = "{\"person\":2,\"thread_id\":7}"},
    {.tool = 13U, .args_json = "{\"person\":0}"},
    {.tool = 13U, .args_json = "{\"person\":2,\"person\":2}"},
    {.tool = 13U, .args_json = "{\"person\":2,\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}"},
    {.tool = 14U, .args_json = "{\"channel\":0,\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"channel\":17,\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"channel\":1}"},
    {.tool = 14U, .args_json = "{\"channel\":\"1\",\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":\"0\"}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":31536000}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":31536001}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":-1}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"channel\":2,\"window_s\":0}"},
    {.tool = 14U, .args_json = "{\"channel\":1,\"window_s\":0,\"window_s\":1}"},
    {.tool = 14U, .args_json = "{\"bogus\":1}"},
    {.tool = 15U, .args_json = "{\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30}"},
    {.tool = 15U, .args_json = "{\"channel\":\"1\",\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":\"30\",\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30,\"closed_days\":\"7\"}"},
    {.tool = 15U, .args_json = "{\"channel\":0,\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":17,\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":0,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":31,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30,\"closed_days\":0}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30,\"closed_days\":8}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":1,\"closed_days\":1}"},
    {.tool = 15U, .args_json = "{\"channel\":16,\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"channel\":2,\"open_days\":30,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30,\"open_days\":29,\"closed_days\":7}"},
    {.tool = 15U, .args_json = "{\"channel\":1,\"open_days\":30,\"closed_days\":7,\"closed_days\":6}"},
    {.tool = 15U, .args_json = "{\"bogus\":1}"},
    {.tool = 16U, .args_json = "{\"confirm\":\"erase thread 11111111111111111111111111111111\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"11111111111111111111111111111111\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":7,\"confirm\":\"erase thread 11111111111111111111111111111111\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"11111111111111111111111111111111\",\"confirm\":7}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"00000000000000000000000000000000\",\"confirm\":\"x\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\",\"confirm\":\"x\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"11\",\"confirm\":\"x\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\",\"confirm\":\"x\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa \"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"thread_id\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\",\"confirm\":\"x\"}"},
    {.tool = 16U, .args_json = "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"x\",\"confirm\":\"x\"}"},
    {.tool = 17U, .args_json = "{}"},
    {.tool = 159U, .args_json = "{}"}
};

static uint8_t inbox_setup_audit_fuzz_take(inbox_setup_audit_fuzz_input *input) {
    uint8_t byte;
    if (input->pos >= input->size) return 0U;
    byte = input->data[input->pos];
    input->pos += 1U;
    return byte;
}

static bool inbox_setup_audit_fuzz_seed(inbox_setup_bench *bench) {
    if (!inbox_setup_bench_open(bench)) return false;
    if (!inbox_setup_bench_seed_owner(bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(bench, 1, "Owner One", "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(bench, 2, "Staff Two", "staff-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(bench, 3, "Gone Three", "gone-fake@example.invalid")) return false;
    return inbox_setup_bench_remove_person(bench, 3);
}

static bool inbox_setup_audit_fuzz_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_setup_call_spec call = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&inbox_setup_audit_fuzz_bench, &call);
}

static void inbox_setup_audit_fuzz_templates(inbox_setup_audit_fuzz_input *input) {
    size_t count = sizeof inbox_setup_audit_fuzz_cases / sizeof inbox_setup_audit_fuzz_cases[0];
    for (uint32_t round = 0; round < 3U; round++) {
        size_t pick = ((size_t)inbox_setup_audit_fuzz_take(input) * 257U +
                       (size_t)inbox_setup_audit_fuzz_take(input)) % count;
        const inbox_setup_audit_fuzz_case *item = &inbox_setup_audit_fuzz_cases[pick];
        (void)inbox_setup_audit_fuzz_call(1U, 1U, item->tool, item->args_json);
    }
}

static void inbox_setup_audit_fuzz_arbitrary(inbox_setup_audit_fuzz_input *input, const char *json) {
    uint8_t caller = (uint8_t)((inbox_setup_audit_fuzz_take(input) % 3U) + 1U);
    uint32_t person = inbox_setup_audit_fuzz_take(input) % 6U;
    uint16_t tool = (uint16_t)(10U + (inbox_setup_audit_fuzz_take(input) % 9U));
    (void)inbox_setup_audit_fuzz_call(caller, person, tool, json);
}

static void inbox_setup_audit_fuzz_raw(inbox_setup_bench *bench, inbox_setup_audit_fuzz_input *input) {
    call_request request = {.ticket = {.conn = 9U, .person = 1U, .tool = 11U, .caller = CALL_CALLER_PERSON},
                            .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = 2U};
    uint8_t mode = inbox_setup_audit_fuzz_take(input);
    uint8_t field = inbox_setup_audit_fuzz_take(input);
    bool stored = (mode & 1U) != 0U;
    if ((mode & 2U) != 0U) request.ticket.tool = (uint16_t)((field & 1U) != 0U ? 160U : 11U);
    if ((mode & 4U) != 0U) request.ticket.caller = (uint8_t)(field % 5U);
    if ((mode & 8U) != 0U) request.address.system = (uint16_t)(field % 18U);
    if ((mode & 16U) != 0U) request.address.slot = (uint16_t)(field % 7U);
    if ((mode & 32U) != 0U) request.ticket.reserved = 1U;
    (void)inbox_setup_audit_step_call(bench, &request, "{}", stored);
}

static void inbox_setup_audit_fuzz_viewed(inbox_setup_bench *bench, inbox_setup_audit_fuzz_input *input) {
    mail_setup_viewed viewed;
    memset(&viewed, 0, sizeof viewed);
    viewed.conn = inbox_setup_audit_fuzz_take(input);
    viewed.person = inbox_setup_audit_fuzz_take(input) % 5U;
    viewed.items = inbox_setup_audit_fuzz_take(input);
    viewed.action = (uint8_t)(inbox_setup_audit_fuzz_take(input) % 9U);
    viewed.outcome = (uint8_t)(inbox_setup_audit_fuzz_take(input) % 6U);
    viewed.caller = (uint8_t)(inbox_setup_audit_fuzz_take(input) % 5U);
    memset(viewed.thread_id, inbox_setup_audit_fuzz_take(input), sizeof viewed.thread_id);
    viewed.reserved[0] = (inbox_setup_audit_fuzz_take(input) % 4U) == 0U ? 1U : 0U;
    bench->time_us = 1769940000000000LL + (int64_t)(inbox_setup_audit_fuzz_take(input) % 4U) * 86400000000LL;
    (void)inbox_setup_audit_fold_viewed(bench, &viewed);
}

static void inbox_setup_audit_fuzz_erase_seeded(const uint8_t *thread_id) {
    char hex[33];
    char args[200];
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(args, sizeof args, "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex, hex);
    (void)inbox_setup_audit_fuzz_call(1U, 1U, 16U, args);
    (void)inbox_setup_audit_fuzz_call(1U, 1U, 16U, args);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    inbox_setup_audit_fuzz_input input = {.data = data, .size = size, .pos = 0U};
    inbox_setup_msg_spec message = {.channel = 1, .msg_tag = 0x21, .thread_tag = 0x31};
    uint8_t thread_id[MAIL_ID_BYTES];
    size_t json_len;
    (void)inbox_setup_audit_fuzz_take(&input);
    (void)inbox_setup_audit_fuzz_take(&input);
    (void)inbox_setup_audit_fuzz_take(&input);
    json_len = input.pos < input.size ? input.size - input.pos : 0U;
    if (json_len > sizeof inbox_setup_audit_fuzz_json - 1U) json_len = sizeof inbox_setup_audit_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = input.data[input.pos + index];
        inbox_setup_audit_fuzz_json[index] = byte == 0U ? ' ' : (char)byte;
    }
    inbox_setup_audit_fuzz_json[json_len] = '\0';
    if (!inbox_setup_audit_fuzz_seed(&inbox_setup_audit_fuzz_bench)) return 0;
    message.out_thread = thread_id;
    (void)inbox_setup_bench_receive(&inbox_setup_audit_fuzz_bench, &message);
    input.pos = 0U;
    inbox_setup_audit_fuzz_arbitrary(&input, inbox_setup_audit_fuzz_json);
    inbox_setup_audit_fuzz_templates(&input);
    inbox_setup_audit_fuzz_raw(&inbox_setup_audit_fuzz_bench, &input);
    inbox_setup_audit_fuzz_viewed(&inbox_setup_audit_fuzz_bench, &input);
    inbox_setup_audit_fuzz_erase_seeded(thread_id);
    return 0;
}
