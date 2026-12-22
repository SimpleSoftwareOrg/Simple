#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/webhead/webhead.h"

static core_str_t token_text(webhead_bytes bytes) {
    core_str_t text = {.ptr = NULL, .len = bytes.len};
    memcpy(&text.ptr, &bytes.bytes, sizeof text.ptr);
    return text;
}

static uint16_t verified(const webhead_signer *signer, webhead_bytes token, char *email, uint16_t *email_len) {
    edgetoken_result_t *result = signer->result;
    edgetoken_input_t input = {.token = token_text(token), .keys = signer->keys, .config = signer->config, .now_utc = signer->now_utc};
    if (edgetoken_run(&input, signer->scratch, signer->scratch_cap, result) != EDGETOKEN_OK) return WEBHEAD_UNAUTHORIZED;
    if (result->identity != EDGETOKEN_IDENTITY_EMAIL || result->email_len >= EDGETOKEN_EMAIL_BYTES) return WEBHEAD_FORBIDDEN;
    memcpy(email, result->email, result->email_len);
    *email_len = result->email_len;
    return 0;
}

uint16_t webhead_token_check(const webhead_signer *signer, const webhead_fields *fields, char *email, uint16_t *email_len) {
    const webhead_field *token = &fields->field[WEBHEAD_FIELD_TOKEN];
    uint16_t status;
    if (token->count == 0 || signer->scratch == NULL || signer->result == NULL) return WEBHEAD_UNAUTHORIZED;
    status = verified(signer, token->value, email, email_len);
    memset(signer->result, 0, sizeof *signer->result);
    memset(signer->scratch, 0, signer->scratch_cap);
    return status;
}

void webhead_wipe(unsigned char *bytes, size_t len, edgetoken_result_t *result) {
    memset(bytes, 0, len);
    memset(result, 0, sizeof *result);
}
