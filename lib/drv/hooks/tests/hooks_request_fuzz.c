#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_REQUEST_FUZZ_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_REQUEST_FUZZ_INSTAGRAM_PATH[] = "/hooks/instagram";
static const uint8_t HOOKS_REQUEST_FUZZ_VALID_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 28\r\n"
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n\r\n";
static const uint8_t HOOKS_REQUEST_FUZZ_VALID_BODY[] = "what do ya want for nothing?";
static const uint8_t HOOKS_REQUEST_FUZZ_VALID_SECRET[] = "Jefe";
static const uint8_t HOOKS_REQUEST_FUZZ_VALID_QUERY[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc-123";
static const uint8_t HOOKS_REQUEST_FUZZ_VALID_TOKEN[] = "verify-token";

static const hooks_config_t HOOKS_REQUEST_FUZZ_CONFIG = {
    {HOOKS_REQUEST_FUZZ_PAGE_PATH, sizeof HOOKS_REQUEST_FUZZ_PAGE_PATH - 1},
    {HOOKS_REQUEST_FUZZ_INSTAGRAM_PATH, sizeof HOOKS_REQUEST_FUZZ_INSTAGRAM_PATH - 1}};

typedef struct hooks_request_fuzz_input_t {
    hooks_bytes_t head;
    hooks_bytes_t body;
    hooks_bytes_t secret;
    hooks_bytes_t token;
    size_t capacity;
} hooks_request_fuzz_input_t;

static uint8_t hooks_request_fuzz_out[1024];
static uint8_t hooks_request_fuzz_short[1024];
static uint8_t hooks_request_fuzz_challenge[300];

static void hooks_request_fuzz_write_answer(const hooks_answer_t *answer) {
    memset(hooks_request_fuzz_short, 0xA5, sizeof hooks_request_fuzz_short);
    size_t written = hooks_answer_write(answer, hooks_request_fuzz_out, sizeof hooks_request_fuzz_out);
    if (written == 0 || written > sizeof hooks_request_fuzz_out) abort();
    if (hooks_answer_write(answer, hooks_request_fuzz_short, written - 1) != 0) abort();
    if (hooks_request_fuzz_short[written - 1] != 0xA5) abort();
}

static void hooks_request_fuzz_note(hooks_result_t result) {
    hooks_counters_t counters = {0};
    hooks_counters_note(&counters, result);
    uint64_t total = counters.bad_request + counters.not_found + counters.too_large + counters.forbidden +
                     counters.internal + counters.accepted + counters.handshake;
    if (total != 1) abort();
}

static void hooks_request_fuzz_refusal(uint16_t status, hooks_result_t result) {
    hooks_answer_t answer = {HOOKS_ANSWER_REFUSAL, status, {NULL, 0}};
    hooks_request_fuzz_write_answer(&answer);
    hooks_request_fuzz_note(result);
}

static hooks_result_t hooks_request_fuzz_result_of_status(uint16_t status) {
    if (status == 400) return HOOKS_RESULT_BAD_REQUEST;
    if (status == 404) return HOOKS_RESULT_NOT_FOUND;
    if (status == 413) return HOOKS_RESULT_TOO_LARGE;
    return HOOKS_RESULT_INTERNAL;
}

static void hooks_request_fuzz_delivery(const hooks_request_t *request, const hooks_request_fuzz_input_t *input) {
    hooks_body_decision_t decision = hooks_body_decide(request, input->body, input->secret);
    if (decision.result == HOOKS_BODY_STORE) {
        if (decision.product != request->product) abort();
        if (request->product != HOOKS_PRODUCT_PAGE && request->product != HOOKS_PRODUCT_INSTAGRAM) abort();
        hooks_answer_t answer = {HOOKS_ANSWER_STORED, 200, {NULL, 0}};
        hooks_request_fuzz_write_answer(&answer);
        hooks_request_fuzz_note(HOOKS_RESULT_ACCEPTED);
        return;
    }
    if (decision.result != HOOKS_BODY_REFUSED_SIGNATURE) abort();
    if (decision.product != HOOKS_PRODUCT_NONE) abort();
    hooks_request_fuzz_refusal(403, HOOKS_RESULT_FORBIDDEN);
}

static void hooks_request_fuzz_handshake(const hooks_request_t *request, const hooks_request_fuzz_input_t *input) {
    hooks_challenge_t out = {hooks_request_fuzz_challenge, input->capacity, 123};
    hooks_handshake_rc_t result = hooks_handshake_decide(request->query, input->token, &out);
    if (result == HOOKS_HANDSHAKE_CHALLENGE) {
        if (out.length > 256 || out.length > out.capacity) abort();
        hooks_answer_t answer = {HOOKS_ANSWER_CHALLENGE, 200, {out.bytes, out.length}};
        hooks_request_fuzz_write_answer(&answer);
        hooks_request_fuzz_note(HOOKS_RESULT_HANDSHAKE);
        return;
    }
    if (result != HOOKS_HANDSHAKE_REFUSED) abort();
    if (out.length != 0) abort();
    hooks_request_fuzz_refusal(403, HOOKS_RESULT_FORBIDDEN);
}

static void hooks_request_fuzz_handle(const hooks_request_t *request, hooks_head_rc_t head_result,
                                      const hooks_request_fuzz_input_t *input) {
    if (head_result == HOOKS_HEAD_NEED_MORE) return;
    if (head_result == HOOKS_HEAD_REFUSED) {
        hooks_request_fuzz_refusal(request->status, hooks_request_fuzz_result_of_status(request->status));
        return;
    }
    if (head_result != HOOKS_HEAD_ADMITTED) abort();
    if (request->route == HOOKS_ROUTE_DELIVERY_PAGE || request->route == HOOKS_ROUTE_DELIVERY_INSTAGRAM) {
        hooks_request_fuzz_delivery(request, input);
        return;
    }
    if (request->route != HOOKS_ROUTE_HANDSHAKE_PAGE && request->route != HOOKS_ROUTE_HANDSHAKE_INSTAGRAM) abort();
    hooks_request_fuzz_handshake(request, input);
}

static void hooks_request_fuzz_run(const hooks_request_fuzz_input_t *input) {
    hooks_request_t request;
    hooks_head_rc_t head_result =
        hooks_head_check(&HOOKS_REQUEST_FUZZ_CONFIG, input->head.bytes, input->head.length, &request);
    hooks_request_fuzz_handle(&request, head_result, input);
}

static void hooks_request_fuzz_split(const uint8_t *data, size_t size) {
    if (size < 4) return;
    hooks_request_fuzz_input_t input;
    size_t available = size - 4;
    size_t head_length = data[0] % (available + 1);
    size_t rest = available - head_length;
    size_t body_length = data[1] % (rest + 1);
    size_t rest_after_body = rest - body_length;
    size_t secret_length = data[2] % (rest_after_body + 1);
    size_t token_length = rest_after_body - secret_length;
    input.head = (hooks_bytes_t){data + 4, head_length};
    input.body = (hooks_bytes_t){data + 4 + head_length, body_length};
    input.secret = (hooks_bytes_t){data + 4 + head_length + body_length, secret_length};
    input.token = (hooks_bytes_t){data + 4 + head_length + body_length + secret_length, token_length};
    input.capacity = data[3];
    hooks_request_fuzz_run(&input);
}

static void hooks_request_fuzz_valid_delivery(void) {
    hooks_request_t request;
    hooks_bytes_t body = {HOOKS_REQUEST_FUZZ_VALID_BODY, sizeof HOOKS_REQUEST_FUZZ_VALID_BODY - 1};
    hooks_bytes_t secret = {HOOKS_REQUEST_FUZZ_VALID_SECRET, sizeof HOOKS_REQUEST_FUZZ_VALID_SECRET - 1};
    hooks_head_rc_t head_result = hooks_head_check(&HOOKS_REQUEST_FUZZ_CONFIG, HOOKS_REQUEST_FUZZ_VALID_HEAD,
                                                   sizeof HOOKS_REQUEST_FUZZ_VALID_HEAD - 1, &request);
    if (head_result != HOOKS_HEAD_ADMITTED) abort();
    hooks_body_decision_t decision = hooks_body_decide(&request, body, secret);
    if (decision.result != HOOKS_BODY_STORE || decision.product != HOOKS_PRODUCT_PAGE) abort();
    hooks_answer_t answer = {HOOKS_ANSWER_STORED, 200, {NULL, 0}};
    hooks_request_fuzz_write_answer(&answer);
}

static void hooks_request_fuzz_valid_handshake(void) {
    hooks_bytes_t query = {HOOKS_REQUEST_FUZZ_VALID_QUERY, sizeof HOOKS_REQUEST_FUZZ_VALID_QUERY - 1};
    hooks_bytes_t token = {HOOKS_REQUEST_FUZZ_VALID_TOKEN, sizeof HOOKS_REQUEST_FUZZ_VALID_TOKEN - 1};
    hooks_challenge_t out = {hooks_request_fuzz_challenge, sizeof hooks_request_fuzz_challenge, 0};
    hooks_handshake_rc_t result = hooks_handshake_decide(query, token, &out);
    if (result != HOOKS_HANDSHAKE_CHALLENGE || out.length != 7) abort();
    hooks_answer_t answer = {HOOKS_ANSWER_CHALLENGE, 200, {out.bytes, out.length}};
    hooks_request_fuzz_write_answer(&answer);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hooks_request_fuzz_valid_delivery();
    hooks_request_fuzz_valid_handshake();
    if (data != NULL) hooks_request_fuzz_split(data, size);
    return 0;
}
