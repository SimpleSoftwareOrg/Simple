#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/fmt/url/url.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

uint8_t cbind_u8_of(uint32_t value) {
    uint8_t out = 0u;
    uint32_t masked = value & 0xFFu;
    memcpy(&out, &masked, sizeof out);
    return out;
}

uint32_t cbind_u32_of(size_t value) {
    uint32_t out = 0u;
    size_t clamped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

bool cbind_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

static bool cbind_config_hdr_ok(const work_club_config_set *header, ev_bytes tail) {
    size_t total;
    if (header == NULL || header->host_bytes == 0u || header->host_bytes > WORK_CLUB_HOST_MAX) return false;
    if (header->path_bytes > WORK_CLUB_PATH_MAX || header->secret_name_bytes > WORK_CLUB_SECRET_MAX) return false;
    total = (size_t)header->host_bytes + header->path_bytes + header->secret_name_bytes;
    return tail.bytes != NULL && tail.len == total;
}

bool cbind_config_valid(const work_club_config_set *header, ev_bytes tail) {
    core_str_t host;
    core_str_t path;
    core_str_t secret;
    if (!cbind_config_hdr_ok(header, tail)) return false;
    host = (core_str_t){(const char *)tail.bytes, header->host_bytes};
    path = (core_str_t){(const char *)(tail.bytes + header->host_bytes), header->path_bytes};
    secret = (core_str_t){(const char *)(tail.bytes + header->host_bytes + header->path_bytes), header->secret_name_bytes};
    if (!http_host_valid(host)) return false;
    if (path.len > 0u && path.ptr[0] != '/') return false;
    return secret.len == 0u || club_request_secret_name_ok(secret);
}

static uint32_t cbind_raw_json_str_len(core_str_t doc, size_t open_quote) {
    size_t pos = open_quote + 1u;
    if (open_quote >= doc.len || doc.ptr[open_quote] != '"') return 0u;
    while (pos < doc.len) {
        if (doc.ptr[pos] == '\\') {
            if (pos + 1u >= doc.len) return 0u;
            pos += 2u;
            continue;
        }
        if (doc.ptr[pos] == '"') return cbind_u32_of(pos - open_quote + 1u);
        pos += 1u;
    }
    return 0u;
}

typedef struct cbind_parse_scan {
    core_str_t doc;
    cbind_text_parsed *parsed;
    uint32_t seen_mask;
    uint16_t depth;
    uint8_t pending_code;
    uint8_t failed;
} cbind_parse_scan;

static bool cbind_store_field_val(cbind_parse_scan *scan, const jpull_tok_t *tok) {
    uint32_t raw_len = cbind_raw_json_str_len(scan->doc, tok->offset);
    uint32_t events = 0u;
    uint32_t bad = 0u;
    work_content_field *slot;
    if (tok->kind != JP_STRING || tok->overlong || raw_len < 2u) return false;
    if (scan->parsed->field_count >= WORK_CONTENT_TEXT_FIELDS_MAX) return false;
    if (!cbind_check_text(tok->text, &events, &bad)) scan->parsed->untypeable_count += bad == 0u ? 1u : bad;
    slot = &scan->parsed->fields[scan->parsed->field_count];
    memset(slot, 0, sizeof *slot);
    if (bad == 0u && !sha256_of(tok->text.ptr == NULL ? "" : tok->text.ptr, tok->text.len, slot->field_hash)) {
        return false;
    }
    slot->offset = cbind_u32_of(tok->offset);
    slot->length = raw_len;
    slot->key_events = events;
    slot->field_code = scan->pending_code;
    scan->parsed->field_count += 1u;
    return true;
}

static bool cbind_on_parse_key(cbind_parse_scan *scan, const jpull_tok_t *tok) {
    uint8_t code;
    uint32_t bit;
    if (scan->depth != 1u || scan->pending_code != 0u || tok->overlong) return false;
    code = cbind_field_code_of(tok->text);
    bit = code > 0u ? (UINT32_C(1) << code) : 0u;
    if (code == 0u || (scan->seen_mask & bit) != 0u) return false;
    scan->seen_mask |= bit;
    scan->pending_code = code;
    return true;
}

static bool cbind_on_parse_token_body(cbind_parse_scan *scan, jpull_kind_t kind, const jpull_tok_t *tok) {
    if (kind == JP_KEY) return cbind_on_parse_key(scan, tok);
    if (scan->depth == 1u && scan->pending_code != 0u && cbind_store_field_val(scan, tok)) {
        scan->pending_code = 0u;
        return true;
    }
    return false;
}

static void cbind_on_parse_token(cbind_parse_scan *scan, jpull_kind_t kind, const jpull_tok_t *tok) {
    if (kind == JP_BEGIN_OBJ && scan->depth == 0u) { scan->depth = 1u; return; }
    if (kind == JP_END_OBJ && scan->depth == 1u && scan->pending_code == 0u) { scan->depth = 0u; return; }
    scan->failed = cbind_on_parse_token_body(scan, kind, tok) ? 0u : 1u;
}

static bool cbind_run_parse_loop(jpull_t *parser, cbind_parse_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return scan->failed == 0u && scan->depth == 0u;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        cbind_on_parse_token(scan, kind, &tok);
        if (scan->failed != 0u) return false;
    }
}

bool cbind_parse_text_blob(core_str_t text, unsigned char *scratch, size_t scratch_cap, cbind_text_parsed *out_parsed) {
    jpull_t parser;
    jpull_limits_t limits = {2u, WORK_CONTENT_TEXT_MAX, false};
    cbind_parse_scan scan = {.doc = text, .parsed = out_parsed};
    if (out_parsed == NULL || scratch == NULL || scratch_cap < WORK_CONTENT_TEXT_MAX) return false;
    memset(out_parsed, 0, sizeof *out_parsed);
    if (text.ptr == NULL || text.len == 0u || text.len > WORK_CONTENT_TEXT_MAX) return false;
    if (!jpull_init(&parser, scratch, scratch_cap, &limits) || !jpull_feed(&parser, text, true)) return false;
    return cbind_run_parse_loop(&parser, &scan);
}

typedef struct cbind_blob_args {
    const cbind_job *job;
    uint8_t blob_hash[WORK_CONTENT_HASH_BYTES];
} cbind_blob_args;

static void cbind_write_blob_args(json_writer_t *writer, const void *context) {
    const cbind_blob_args *args = context;
    club_request_put_text(writer, "action", core_str_from_cstr("desk_blob"));
    club_request_put_hash(writer, "job_id", args->job->job_id, WORK_CONTENT_ID_BYTES);
    club_request_put_number(writer, "lease_seq", args->job->lease_seq);
    club_request_put_hash(writer, "hash", args->blob_hash, WORK_CONTENT_HASH_BYTES);
}

uint32_t cbind_build_blob_req(const cbind_req_ctx *ctx, club_request_built *built) {
    const content_bind_state *state = ctx->state;
    const cbind_config *config = &state->config;
    cbind_blob_args args = {.job = &state->job};
    const club_request_call call = {
        .host = {config->host, config->host_bytes}, .path = {config->path, config->path_bytes},
        .secret_name = {config->secret_name, config->secret_name_bytes}, .event = ctx->event, .go_seq = ctx->head->seq,
        .write_args = cbind_write_blob_args, .context = &args, .json_most = CBIND_REQ_JSON_MAX, .tail_most = CBIND_REQ_TAIL_MAX,
        .to_blob = 1u};
    uint32_t expected_len = 0u;
    if (config->configured == 0u) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (state->has_job == 0u || state->phase != CBIND_PHASE_FETCHING) return OUTCALL_OUTCOME_REFUSED;
    if (!cbind_expected_blob(state, state->fetch_slot, args.blob_hash, &expected_len)) return OUTCALL_OUTCOME_REFUSED;
    return club_request_build(&call, ctx->scratch, built);
}
