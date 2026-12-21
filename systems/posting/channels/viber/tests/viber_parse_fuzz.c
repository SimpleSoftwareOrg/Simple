#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/viber/viber_parse.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool is_valid_token(const char *ptr, uint8_t len) {
    if (len == 0 || len > 19 || ptr[0] < '1' || ptr[0] > '9') return false;
    for (uint8_t idx = 0; idx < len; idx++) {
        if (ptr[idx] < '0' || ptr[idx] > '9') return false;
    }
    return true;
}

static void check_parsed_invariants(const viber_parsed *parsed) {
    if (parsed->outcome == OUTCALL_OUTCOME_OK) {
        if (parsed->status_code != 0 || parsed->exchanged != 1) abort();
        if (parsed->message_bytes != 2 || memcmp(parsed->status_message, "ok", 2) != 0) abort();
        if (!is_valid_token(parsed->message_token, parsed->token_bytes)) abort();
    } else if (parsed->token_bytes != 0) {
        abort();
    }
}

static viber_parse_scratch fuzz_scratch;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    viber_parsed parsed;
    outcall_answered_headers ans;
    outcall_result res;
    channels_done_arg done;
    core_str_t body = {(const char *)data, size};
    viber_parse_body(body, &fuzz_scratch, &parsed);
    check_parsed_invariants(&parsed);
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 1;
    ans.outcome = 0;
    ans.status = 200;
    ans.exchanged = 1;
    ans.body_bytes = (uint32_t)size;
    viber_parse_answered(&ans, body, &fuzz_scratch, &res);
    memcpy(&done, res.done_arg, sizeof done);
    if (res.outcome == OUTCALL_OUTCOME_OK && !is_valid_token(done.remote_id, done.remote_id_bytes)) abort();
    return 0;
}
