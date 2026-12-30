#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/webhead/src/webhead_parts.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/fmt/claims/claims.h"

enum { WEBHEAD_NAME_ROOM = 8 };

static const char SAME_ORIGIN[] = "same-origin";
static const char TYPED_ADDRESS[] = "none";
static const char SAME_SITE[] = "same-site";
static const char OTHER_SITE[] = "cross-site";
static const char CLIENT_CLAIM[] = "common_name";
static void *(*const volatile wipe_with)(void *, int, size_t) = memset;

void webhead_zero(void *bytes, size_t len) { (void)wipe_with(bytes, 0, len); }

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

bool webhead_writing_passes(const webhead_fields *fields, core_str_t origin) {
    const webhead_field *sent = &fields->field[WEBHEAD_FIELD_ORIGIN];
    const webhead_field *fetch_site = &fields->field[WEBHEAD_FIELD_FETCH_SITE];
    if (sent->count != 1 || fetch_site->count != 1) return false;
    if (!webhead_equal(sent->value, origin)) return false;
    return webhead_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN));
}

core_str_t webhead_text(webhead_bytes bytes) {
    core_str_t text = {.ptr = NULL, .len = bytes.len};
    memcpy(&text.ptr, &bytes.bytes, sizeof text.ptr);
    return text;
}

void webhead_nobody(webhead_person *person) {
    person->email_len = 0;
    person->viewer = false;
    if (person->email_cap != 0) person->email[0] = '\0';
}

static bool names_a_client(const webhead_signer *signer, core_str_t token) {
    char room[WEBHEAD_NAME_ROOM];
    size_t len = 0;
    claims_query_t query = {token, CLAIMS_PAYLOAD, core_str_from_cstr(CLIENT_CLAIM)};
    claims_scratch_t scratch = {signer->scratch, signer->scratch_cap};
    claims_buf_t out = {room, sizeof room, &len};
    claims_rc_t found = claims_string(query, scratch, out);
    return found != CLAIMS_E_MISSING;
}

static bool is_the_viewer(const webhead_signer *signer) {
    const core_str_t *viewer = signer->site->viewer;
    core_str_t client = {.ptr = signer->result->client_id, .len = signer->result->client_id_len};
    return viewer != NULL && viewer->len > 0 && core_str_eq(client, *viewer);
}

static uint16_t service_status(const webhead_signer *signer, bool reading, webhead_person *person) {
    if (!reading || !is_the_viewer(signer)) return WEBHEAD_FORBIDDEN;
    person->viewer = true;
    return 0;
}

static uint16_t email_status(const webhead_signer *signer, core_str_t token, webhead_person *person) {
    const edgetoken_result_t *result = signer->result;
    if (result->email_len >= person->email_cap) return WEBHEAD_FORBIDDEN;
    if (signer->site->viewer != NULL && names_a_client(signer, token)) return WEBHEAD_FORBIDDEN;
    memcpy(person->email, result->email, result->email_len);
    person->email[result->email_len] = '\0';
    person->email_len = result->email_len;
    return 0;
}

static uint16_t verified(const webhead_signer *signer, webhead_bytes bytes, bool reading, webhead_person *person) {
    core_str_t token = webhead_text(bytes);
    edgetoken_input_t input = {.token = token, .keys = signer->keys, .config = &signer->site->token, .now_utc = signer->now_utc};
    if (edgetoken_run(&input, signer->scratch, signer->scratch_cap, signer->result) != EDGETOKEN_OK) return WEBHEAD_UNAUTHORIZED;
    if (signer->result->identity == EDGETOKEN_IDENTITY_SERVICE) return service_status(signer, reading, person);
    return signer->result->identity == EDGETOKEN_IDENTITY_EMAIL ? email_status(signer, token, person) : WEBHEAD_FORBIDDEN;
}

uint16_t webhead_token_status(const webhead_signer *signer, const webhead_field *token, bool reading, webhead_person *person) {
    uint16_t status;
    if (token->count != 1 || signer->scratch == NULL || signer->result == NULL) return WEBHEAD_UNAUTHORIZED;
    status = verified(signer, token->value, reading, person);
    webhead_zero(signer->result, sizeof *signer->result);
    webhead_zero(signer->scratch, signer->scratch_cap);
    return status;
}

uint16_t webhead_person_check(const webhead_fields *fields, const webhead_signer *signer, const webhead_asked *asked,
                              webhead_person *person) {
    core_str_t origin = signer->site->origin;
    bool passes = asked->reading ? reading_passes(fields, origin, asked) : webhead_writing_passes(fields, origin);
    webhead_nobody(person);
    if (!passes) return WEBHEAD_FORBIDDEN;
    if (signer->sessions == NULL) return webhead_token_status(signer, &fields->field[WEBHEAD_FIELD_TOKEN], asked->reading, person);
    return webhead_sessions_status(fields, signer, asked->reading, person);
}

void webhead_wipe(unsigned char *bytes, size_t len, edgetoken_result_t *result) {
    webhead_zero(bytes, len);
    webhead_zero(result, sizeof *result);
}
