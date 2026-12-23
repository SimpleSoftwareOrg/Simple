#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/telegram/telegram_parse.h"

static unsigned char fuzz_scratch[TELEGRAM_PARSE_JSON_SCRATCH];

static uint16_t pick_status(uint8_t byte) {
    static const uint16_t table[] = {0u, 200u, 204u, 302u, 400u, 401u, 403u, 404u, 413u, 429u, 500u, 502u, 503u, 700u};
    return table[byte % (sizeof table / sizeof table[0])];
}

static uint16_t pick_op(uint8_t byte) {
    static const uint16_t ops[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    return ops[byte % 3u];
}

static bool valid_msg_ok(const telegram_parsed *parsed) {
    return parsed->has_ok_true != 0 && parsed->has_message_id != 0 && parsed->message_id > 0;
}

static void check_ok_invariants(uint16_t operation, const telegram_parsed *parsed) {
    if (operation == CHANNELS_OP_SEND && !valid_msg_ok(parsed)) abort();
    if (operation == CHANNELS_OP_EDIT && parsed->not_modified == 0 && !valid_msg_ok(parsed)) abort();
    if (operation == CHANNELS_OP_DELETE && (parsed->has_ok_true == 0 || parsed->has_delete_true == 0) &&
        parsed->result.http_status != 400u) {
        abort();
    }
}

static void check_5xx(const outcall_answered *event, const telegram_parsed *parsed, uint8_t flags) {
    if (event->outcome != 0u || event->status < 500u || event->status > 599u) return;
    if (parsed->result.outcome != OUTCALL_OUTCOME_UNKNOWN) abort();
    if (parsed->result.exchanged != 1u || (flags & CHANNELS_DONE_FLAG_EXCHANGED) == 0) abort();
}

static void check_invariants(uint16_t operation, const outcall_answered *event, const telegram_parsed *parsed) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    if (parsed->result.http_status > CHANNELS_HTTP_STATUS_MAX) abort();
    if (parsed->result.retry_after_s > CHANNELS_WAIT_MAX_S) abort();
    if (parsed->result.exchanged > 1u || done.remote_id_bytes > CHANNELS_DONE_REMOTE_ID_MAX) abort();
    if (parsed->desc_bytes > TELEGRAM_DESC_MAX) abort();
    if (parsed->result.outcome == OUTCALL_OUTCOME_OK) {
        if (event->outcome != 0u) abort();
        check_ok_invariants(operation, parsed);
    }
    check_5xx(event, parsed, done.flags);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    outcall_answered event;
    telegram_parsed parsed;
    telegram_ref ref = {.bytes = 2u, .value = "42"};
    telegram_parse_input input;
    memset(&event, 0, sizeof event);
    memset(&input, 0, sizeof input);
    input.event = &event;
    input.call_ref = &ref;
    input.scratch = fuzz_scratch;
    input.scratch_cap = sizeof fuzz_scratch;
    input.operation = CHANNELS_OP_SEND;
    if (size >= 3u) {
        input.operation = pick_op(data[0]);
        event.status = pick_status(data[1]);
        event.outcome = (uint8_t)(data[2] % 12u);
        event.exchanged = (uint8_t)(data[2] & 1u);
        input.body = (core_str_t){(const char *)(data + 3u), size - 3u};
    } else if (size > 0u) {
        input.body = (core_str_t){(const char *)data, size};
    }
    if (event.outcome == 0u) event.exchanged = 1u;
    if (telegram_parse_answer(&input, &parsed)) check_invariants(input.operation, &event, &parsed);
    return 0;
}
