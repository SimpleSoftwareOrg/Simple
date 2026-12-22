#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/webhead/webhead.h"

static const char SAME_ORIGIN[] = "same-origin";
static const char TYPED_ADDRESS[] = "none";
static const char SAME_SITE[] = "same-site";
static const char OTHER_SITE[] = "cross-site";

static bool from_elsewhere(webhead_bytes fetch_site) {
    return webhead_equal(fetch_site, core_str_from_cstr(SAME_SITE)) || webhead_equal(fetch_site, core_str_from_cstr(OTHER_SITE));
}

static bool reading_passes(const webhead_fields *fields, core_str_t origin, const webhead_asked *asked) {
    const webhead_field *sent = &fields->field[WEBHEAD_FIELD_ORIGIN];
    const webhead_field *fetch_site = &fields->field[WEBHEAD_FIELD_FETCH_SITE];
    if (sent->count > 1 || fetch_site->count > 1) return false;
    if (sent->count == 1 && !webhead_equal(sent->value, origin)) return false;
    if (fetch_site->count == 0) return asked->site_optional;
    if (webhead_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN))) return true;
    if (webhead_equal(fetch_site->value, core_str_from_cstr(TYPED_ADDRESS))) return true;
    return from_elsewhere(fetch_site->value) && asked->page_itself;
}

static bool writing_passes(const webhead_fields *fields, core_str_t origin) {
    const webhead_field *sent = &fields->field[WEBHEAD_FIELD_ORIGIN];
    const webhead_field *fetch_site = &fields->field[WEBHEAD_FIELD_FETCH_SITE];
    if (sent->count != 1 || fetch_site->count != 1) return false;
    if (!webhead_equal(sent->value, origin)) return false;
    return webhead_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN));
}

static core_str_t token_text(webhead_bytes bytes) {
    core_str_t text = {.ptr = NULL, .len = bytes.len};
    memcpy(&text.ptr, &bytes.bytes, sizeof text.ptr);
    return text;
}

static uint16_t verified(const webhead_signer *signer, webhead_bytes token, webhead_person *person) {
    edgetoken_result_t *result = signer->result;
    edgetoken_input_t input = {.token = token_text(token), .keys = signer->keys, .config = &signer->site->token, .now_utc = signer->now_utc};
    if (edgetoken_run(&input, signer->scratch, signer->scratch_cap, result) != EDGETOKEN_OK) return WEBHEAD_UNAUTHORIZED;
    if (result->identity != EDGETOKEN_IDENTITY_EMAIL || result->email_len >= person->email_cap) return WEBHEAD_FORBIDDEN;
    memcpy(person->email, result->email, result->email_len);
    person->email[result->email_len] = '\0';
    person->email_len = result->email_len;
    return 0;
}

static uint16_t token_status(const webhead_signer *signer, const webhead_field *token, webhead_person *person) {
    uint16_t status;
    if (token->count != 1 || signer->scratch == NULL || signer->result == NULL) return WEBHEAD_UNAUTHORIZED;
    status = verified(signer, token->value, person);
    memset(signer->result, 0, sizeof *signer->result);
    memset(signer->scratch, 0, signer->scratch_cap);
    return status;
}

uint16_t webhead_person_check(const webhead_fields *fields, const webhead_signer *signer, const webhead_asked *asked,
                              webhead_person *person) {
    core_str_t origin = signer->site->origin;
    bool passes = asked->reading ? reading_passes(fields, origin, asked) : writing_passes(fields, origin);
    person->email_len = 0;
    if (person->email_cap != 0) person->email[0] = '\0';
    if (!passes) return WEBHEAD_FORBIDDEN;
    return token_status(signer, &fields->field[WEBHEAD_FIELD_TOKEN], person);
}

void webhead_wipe(unsigned char *bytes, size_t len, edgetoken_result_t *result) {
    memset(bytes, 0, len);
    memset(result, 0, sizeof *result);
}
