#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/access/src/access_internal.h"
#include "lib/fmt/claims/claims.h"
#include "lib/view/caller/caller.h"

static const char email_claim[] = "email";
static const char no_text[] = "";

static core_str_t empty_text(void) {
    return (core_str_t){no_text, 0};
}

static bool same_bytes(core_str_t left, core_str_t right) {
    if (left.len != right.len || left.ptr == NULL || right.ptr == NULL) {
        return false;
    }
    return memcmp(left.ptr, right.ptr, left.len) == 0;
}

static bool matches_client(core_str_t client_id, core_str_t configured) {
    return configured.len > 0 && same_bytes(client_id, configured);
}

static uint8_t identity_of(const edge_access_config *config, const edgetoken_result_t *result) {
    size_t client_id_bytes = result->client_id_len < EDGETOKEN_CLIENT_ID_BYTES ? result->client_id_len : 0u;
    core_str_t client_id = {result->client_id, client_id_bytes};
    if (result->identity == EDGETOKEN_IDENTITY_EMAIL) {
        return EDGE_IDENTITY_EMAIL;
    }
    if (result->identity != EDGETOKEN_IDENTITY_SERVICE) {
        return 0;
    }
    if (matches_client(client_id, config->reader_client_id)) {
        return EDGE_IDENTITY_READER;
    }
    if (matches_client(client_id, config->desk_client_id)) {
        return HTTP_IDENTITY_DESK;
    }
    if (matches_client(client_id, config->inbox_client_id)) {
        return HTTP_IDENTITY_INBOX;
    }
    return EDGE_IDENTITY_OTHER;
}

static edgetoken_verdict_t known_verdict(edgetoken_verdict_t verdict) {
    return (unsigned int)verdict <= HTTP_VERDICT_MAX ? verdict : EDGETOKEN_E_SHAPE;
}

static void take_result(edge_job *job, edgetoken_verdict_t verdict) {
    caller_check *check = &job->decision.check;
    const edgetoken_result_t *result = job->work.result;
    edgetoken_verdict_t known = known_verdict(verdict);
    bool passed = verdict == EDGETOKEN_OK;
    check->checked = 1;
    check->verdict = core_at_most_u8(known, HTTP_VERDICT_MAX);
    check->verdict_class = core_at_most_u8(edgetoken_class(known), UINT8_MAX);
    check->times = result->times & (EDGETOKEN_HAS_EXP | EDGETOKEN_HAS_NBF);
    check->exp_utc = (check->times & EDGETOKEN_HAS_EXP) != 0 ? result->exp_utc : 0;
    check->nbf_utc = (check->times & EDGETOKEN_HAS_NBF) != 0 ? result->nbf_utc : 0;
    check->identity = passed ? identity_of(job->config, result) : 0u;
    if (result->kid_len <= HTTP_KID_MAX) {
        job->decision.kid = (core_str_t){result->kid, result->kid_len};
    }
    if (check->identity == EDGE_IDENTITY_EMAIL && result->email_len <= HTTP_EMAIL_MAX) {
        job->decision.email = (core_str_t){result->email, result->email_len};
    }
}

static const signin_store *keys_of(const edge_access_config *config) {
    return config->keys == NULL ? NULL : config->keys(config->keys_context);
}

void edge_check_token(edge_job *job) {
    const edge_access_config *config = job->config;
    edgetoken_config_t settings = {config->issuer, config->audience};
    edgetoken_input_t input = {job->request.token, keys_of(config), &settings, job->frame->now_utc};
    edgetoken_verdict_t verdict;
    job->work.used = EDGE_WORK_BYTES;
    verdict = edgetoken_run(&input, job->work.scratch, EDGETOKEN_SCRATCH_BYTES, job->work.result);
    take_result(job, verdict);
}

void edge_take_claim(edge_job *job) {
    const caller_check *check = &job->decision.check;
    core_str_t name = {email_claim, sizeof email_claim - 1u};
    size_t len = 0;
    claims_rc_t outcome;
    if (check->checked != 1u || check->mode != EDGE_MODE_LOG || check->verdict == EDGETOKEN_OK) {
        return;
    }
    claims_query_t query = {job->request.token, CLAIMS_PAYLOAD, name};
    claims_scratch_t scratch = {job->work.scratch, CLAIMS_SCRATCH_BYTES};
    claims_buf_t out = {job->work.claim, EDGE_CLAIM_CAP, &len};
    outcome = claims_string(query, scratch, out);
    if (outcome == CLAIMS_OK && len <= HTTP_CLAIM_MAX) {
        job->decision.claim = (core_str_t){job->work.claim, len};
    }
}

static bool forged(const edge_job *job) {
    const caller_check *check = &job->decision.check;
    caller_admission admission;
    if (check->mode != EDGE_MODE_ENFORCE || check->checked != 1u) {
        return false;
    }
    admission = caller_admit(check, NULL, empty_text());
    return admission.kind == CALLER_ADMIT_FORGED;
}

static bool served(const edge_job *job) {
    const edge_access_config *config = job->config;
    httproute_row rows[HTTPROUTE_ROWS_MAX];
    httproute_table table = {0};
    const endpoints_rows *state = config->endpoints == NULL ? NULL : config->endpoints(config->endpoints_context);
    memset(rows, 0, sizeof rows);
    if (state == NULL || !endpoints_route_table(state, rows, &table)) {
        return false;
    }
    return httproute_match(&table, job->request.path, job->request.verb, NULL) == HTTPROUTE_SERVE;
}

static void refuse(edge_decision *decision, uint8_t reason, uint16_t status) {
    decision->reason = reason;
    decision->status = status;
}

static bool constant_time_equal(core_str_t presented, const edge_local_entry *entry) {
    size_t diff = presented.len ^ entry->token_len;
    if (presented.ptr == NULL || entry->token_len == 0 || entry->token_len > EDGE_LOCAL_TOKEN_MAX) {
        return false;
    }
    for (size_t byte_index = 0; byte_index < EDGE_LOCAL_TOKEN_MAX; byte_index++) {
        unsigned char left = byte_index < presented.len ? (unsigned char)presented.ptr[byte_index] : 0u;
        unsigned char right = (unsigned char)entry->token[byte_index];
        diff |= (size_t)(left ^ right);
    }
    return diff == 0;
}

static uint32_t match_local(const edge_local_table *table, core_str_t token) {
    uint32_t matched = EDGE_LOCAL_MAX;
    uint8_t count = table->count <= EDGE_LOCAL_MAX ? table->count : 0u;
    for (uint32_t index = 0; index < count; index++) {
        const edge_local_entry *entry = &table->entries[index];
        bool same = constant_time_equal(token, entry);
        if (same && matched == EDGE_LOCAL_MAX) {
            matched = index;
        }
    }
    return matched;
}

static void apply_local_entry(edge_job *job, const edge_local_entry *entry) {
    caller_check *check = &job->decision.check;
    check->verdict = EDGETOKEN_OK;
    check->verdict_class = EDGETOKEN_PASS;
    check->identity = EDGE_IDENTITY_EMAIL;
    if (entry->email_len <= HTTP_EMAIL_MAX) {
        job->decision.email = (core_str_t){entry->email, entry->email_len};
    }
}

static void check_local_token(edge_job *job) {
    const edge_local_table *table = job->config->local;
    caller_check *check = &job->decision.check;
    uint32_t matched = match_local(table, job->request.token);
    check->checked = 1;
    check->mode = EDGE_MODE_ENFORCE;
    check->times = 0;
    check->exp_utc = 0;
    check->nbf_utc = 0;
    if (matched < EDGE_LOCAL_MAX) {
        apply_local_entry(job, &table->entries[matched]);
    } else {
        check->verdict = EDGETOKEN_E_SIGNATURE;
        check->verdict_class = EDGETOKEN_FORGED;
        check->identity = 0u;
    }
}

static void open_decision(edge_job *job) {
    edge_decision *decision = &job->decision;
    decision->kid = empty_text();
    decision->email = empty_text();
    decision->claim = empty_text();
    decision->check.present = job->request.token.ptr != NULL ? 1u : 0u;
    decision->check.mode =
        job->config->local == NULL && job->config->mode == EDGE_MODE_LOG ? EDGE_MODE_LOG : EDGE_MODE_ENFORCE;
}

static void judge(edge_job *job) {
    const edge_access_config *config = job->config;
    edge_decision *decision = &job->decision;
    if (forged(job)) {
        refuse(decision, HTTP_REFUSED_FORGED, EDGE_STATUS_FORBIDDEN);
    } else if (!httproute_origin(config->origins, config->origin_count, job->request.origin)) {
        refuse(decision, HTTP_REFUSED_ORIGIN, EDGE_STATUS_FORBIDDEN);
    } else if (!served(job)) {
        refuse(decision, HTTP_REFUSED_ENDPOINT, 0);
    } else {
        edge_take_claim(job);
    }
}

static bool local_checked(edge_job *job) {
    if (job->decision.check.present == 0u && job->session.state == EDGE_SESSION_NONE) {
        return false;
    }
    if (job->decision.check.present == 1u) {
        check_local_token(job);
    }
    return true;
}

static bool credentials_checked(edge_job *job) {
    if (job->config->local != NULL) {
        return local_checked(job);
    }
    if (job->decision.check.present == 1u) {
        edge_check_token(job);
    }
    return true;
}

void edge_decide(edge_job *job) {
    open_decision(job);
    if (!job->frame->now_known) {
        refuse(&job->decision, HTTP_REFUSED_UNSYNCED, EDGE_STATUS_UNSYNCED);
        return;
    }
    edge_door_ask(job);
    if (!credentials_checked(job) || !edge_door_settle(job)) {
        refuse(&job->decision, HTTP_REFUSED_FORGED, EDGE_STATUS_FORBIDDEN);
        return;
    }
    judge(job);
}
