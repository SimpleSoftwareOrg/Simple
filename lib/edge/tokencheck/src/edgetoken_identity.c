#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/tokencheck/src/edgetoken_internal.h"

enum { EMAIL_FIRST_BYTE = 0x21, EMAIL_DELETE_BYTE = 0x7F, CLIENT_ID_FIRST_BYTE = 0x21, CLIENT_ID_LAST_BYTE = 0x7E };

static const edgetoken_member_t client_id_member = {CLAIMS_PAYLOAD, "common_name", EDGETOKEN_CLIENT_ID_BYTES};
static const edgetoken_member_t email_member = {CLAIMS_PAYLOAD, "email", EDGETOKEN_EMAIL_BYTES};

static bool email_ok(core_str_t email) {
    bool at_seen = false;
    for (size_t index = 0; index < email.len; index++) {
        unsigned char byte = (unsigned char)email.ptr[index];
        if (byte < EMAIL_FIRST_BYTE || byte == EMAIL_DELETE_BYTE) {
            return false;
        }
        at_seen = at_seen || byte == '@';
    }
    return at_seen;
}

static bool client_id_ok(core_str_t client_id) {
    for (size_t index = 0; index < client_id.len; index++) {
        unsigned char byte = (unsigned char)client_id.ptr[index];
        if (byte < CLIENT_ID_FIRST_BYTE || byte > CLIENT_ID_LAST_BYTE) {
            return false;
        }
    }
    return client_id.len > 0;
}

static bool keep_email(edgetoken_result_t *out, core_str_t email) {
    if (!core_narrow_u16(email.len, &out->email_len)) {
        return false;
    }
    memcpy(out->email, email.ptr, email.len);
    out->email[email.len] = 0;
    out->identity = EDGETOKEN_IDENTITY_EMAIL;
    return true;
}

static bool keep_client_id(edgetoken_result_t *out, core_str_t client_id) {
    if (!core_narrow_u8(client_id.len, &out->client_id_len)) {
        return false;
    }
    memcpy(out->client_id, client_id.ptr, client_id.len);
    out->client_id[client_id.len] = 0;
    out->identity = EDGETOKEN_IDENTITY_SERVICE;
    return true;
}

static edgetoken_verdict_t service_verdict(const edgetoken_job_t *job) {
    core_str_t client_id = {NULL, 0};
    claims_rc_t outcome = edgetoken_read_string(job, client_id_member, &client_id);
    if (outcome != CLAIMS_OK || !client_id_ok(client_id)) {
        return EDGETOKEN_E_EMAIL;
    }
    return keep_client_id(job->out, client_id) ? EDGETOKEN_OK : EDGETOKEN_E_EMAIL;
}

edgetoken_verdict_t edgetoken_identity_verdict(const edgetoken_job_t *job) {
    core_str_t email = {NULL, 0};
    claims_rc_t outcome = edgetoken_read_string(job, email_member, &email);
    if (outcome == CLAIMS_E_MISSING) {
        return service_verdict(job);
    }
    if (outcome != CLAIMS_OK || !email_ok(email)) {
        return EDGETOKEN_E_EMAIL;
    }
    return keep_email(job->out, email) ? EDGETOKEN_OK : EDGETOKEN_E_EMAIL;
}
