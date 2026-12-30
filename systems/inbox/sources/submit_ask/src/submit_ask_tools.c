#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

static const char *const submit_ask_submit_names[] = {
    "site", "message_id", "time_utc", "sender", "thread", "text_blob", "text"};
static const char *const submit_ask_blob_names[] = {"hash", "bytes"};
static const char *const submit_ask_known_names[] = {"site", "message_ids"};

static const args_keys submit_ask_submit_keys = {.names = submit_ask_submit_names, .count = 7,
                                                 .echo = ARGS_ECHO_NONE};
static const args_keys submit_ask_blob_keys = {.names = submit_ask_blob_names, .count = 2,
                                               .echo = ARGS_ECHO_NONE};
static const args_keys submit_ask_known_keys = {.names = submit_ask_known_names, .count = 2,
                                                .echo = ARGS_ECHO_NONE};

static const args_field submit_ask_site_field = {.name = "site", .missing = "bad", .wrong = "bad"};
static const args_field submit_ask_msg_id_field = {.name = "message_id", .missing = "bad", .wrong = "bad"};
static const args_field submit_ask_sender_field = {.name = "sender", .missing = "bad", .wrong = "bad"};
static const args_field submit_ask_thread_field = {.name = "thread", .missing = "bad", .wrong = "bad"};
static const args_field submit_ask_time_field = {.name = "time_utc", .missing = "bad", .wrong = "bad",
                                                 .low = 0, .high = INT64_MAX};
static const args_field submit_ask_blob_field = {.name = "text_blob", .missing = "bad", .wrong = "bad"};
static const args_field submit_ask_ids_field = {.name = "message_ids", .missing = "bad", .wrong = "bad"};

static bool submit_ask_read_site(const submit_ask_run *run, core_str_t *out_site) {
    if (args_string(run->reader, &submit_ask_site_field, out_site) != ARGS_GIVEN) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    if (!submit_ask_site_allowed(run->book, *out_site)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_SITE, true);
        return false;
    }
    return true;
}

static bool submit_ask_read_blob_size(const json_value_t *blob, submit_ask_mail_fields *fields,
                                      const submit_ask_run *run) {
    uint64_t size = 0;
    if (!json_get_u64(json_obj_get(blob, core_str_from_cstr("bytes")), &size)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    if (size > submit_ask_max_text_bytes(run->book) || !submit_ask_narrow_u32(size, &fields->text_bytes)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_TOO_LARGE, true);
        return false;
    }
    return true;
}

static bool submit_ask_read_blob_member(const json_value_t *blob, submit_ask_mail_fields *fields,
                                        const submit_ask_run *run) {
    core_str_t hash_str = {NULL, 0};
    if (!json_get_str(json_obj_get(blob, core_str_from_cstr("hash")), &hash_str) ||
        !submit_ask_parse_sha256_hex(hash_str, fields->text_hash)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_HASH, true);
        return false;
    }
    return submit_ask_read_blob_size(blob, fields, run);
}

static bool submit_ask_parse_blob(const submit_ask_run *run, submit_ask_mail_fields *fields) {
    const json_value_t *blob = NULL;
    if (args_presence(run->reader, &submit_ask_blob_field, &blob) != ARGS_GIVEN) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_INLINE, true);
        return false;
    }
    if (json_type(blob) != JSON_OBJECT ||
        !args_known_in(run->reader, blob, &submit_ask_blob_keys, (core_str_t){NULL, 0})) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    return submit_ask_read_blob_member(blob, fields, run);
}

static bool submit_ask_read_digest_field(const submit_ask_run *run, const args_field *field,
                                         uint8_t out_hash[SOURCES_HASH_BYTES]) {
    core_str_t raw = {NULL, 0};
    if (args_string(run->reader, field, &raw) != ARGS_GIVEN) return false;
    return submit_ask_parse_sha256_hex(raw, out_hash);
}

static bool submit_ask_parse_identities(const submit_ask_run *run, submit_ask_mail_fields *fields) {
    if (!submit_ask_read_digest_field(run, &submit_ask_msg_id_field, fields->ext_id_hash)) return false;
    if (!submit_ask_read_digest_field(run, &submit_ask_sender_field, fields->sender_hash)) return false;
    return submit_ask_read_digest_field(run, &submit_ask_thread_field, fields->thread_hash);
}

static bool submit_ask_check_submit_keys(const submit_ask_run *run) {
    if (args_value(run->reader, "text") != NULL) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_INLINE, true);
        return false;
    }
    args_known(run->reader, &submit_ask_submit_keys);
    if (args_failing(run->reader)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    return true;
}

static bool submit_ask_parse_mail(const submit_ask_run *run, submit_ask_mail_fields *fields) {
    uint64_t stamp = 0;
    if (!submit_ask_check_submit_keys(run) || !submit_ask_read_site(run, &fields->site)) return false;
    if (args_u64(run->reader, &submit_ask_time_field, &stamp) != ARGS_GIVEN) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_TIME, true);
        return false;
    }
    fields->message_utc = (int64_t)stamp;
    if (!submit_ask_parse_identities(run, fields)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_DIGEST, true);
        return false;
    }
    return submit_ask_parse_blob(run, fields) &&
           submit_ask_dedup_hash(fields->site, fields->ext_id_hash, fields->dedup_hash);
}

static bool submit_ask_emit_ready_part(const submit_ask_run *run, const submit_ask_mail_fields *fields) {
    sources_message_ready ready = {.text_bytes = fields->text_bytes, .channel = SOURCES_CHANNEL_MAIL};
    memcpy(ready.ext_id_hash, fields->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(ready.thread_key_hash, fields->thread_hash, SOURCES_HASH_BYTES);
    memcpy(ready.text_hash, fields->text_hash, SOURCES_HASH_BYTES);
    memcpy(ready.sender_hash, fields->sender_hash, SOURCES_HASH_BYTES);
    return submit_ask_emit_message_ready(run->out, &ready);
}

static bool submit_ask_emit_seen_part(const submit_ask_run *run, const submit_ask_mail_fields *fields) {
    sources_submit_seen seen = {.submitted_utc = run->now_utc, .message_utc = fields->message_utc};
    memcpy(seen.dedup_hash, fields->dedup_hash, SOURCES_HASH_BYTES);
    memcpy(seen.worker_hash, run->worker_hash, SOURCES_HASH_BYTES);
    return submit_ask_emit_submit_seen(run->out, &seen);
}

static void submit_ask_emit_stored(const submit_ask_run *run, const submit_ask_mail_fields *fields) {
    submit_ask_answer_spec spec = {.outcome = SOURCES_SUBMIT_OUTCOME_STORED,
                                   .reason = SOURCES_SUBMIT_REASON_NONE, .known_bits = 0,
                                   .is_error = 0, .rows = 1, .text = core_str_from_cstr("stored")};
    if (!submit_ask_emit_ready_part(run, fields)) return;
    if (!submit_ask_emit_seen_part(run, fields)) return;
    submit_ask_answer(run->call, &spec, run->out);
}

void submit_ask_handle_submit(const submit_ask_run *run) {
    submit_ask_mail_fields fields;
    memset(&fields, 0, sizeof fields);
    if (!submit_ask_parse_mail(run, &fields)) return;
    if (submit_ask_rate_used(run->book, run->worker_hash, run->now_utc) >= submit_ask_rate_limit(run->book)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_RATE, true);
        return;
    }
    if (submit_ask_dedup_seen(run->book, fields.dedup_hash)) {
        submit_ask_answer_spec known = {.outcome = SOURCES_SUBMIT_OUTCOME_KNOWN,
                                        .reason = SOURCES_SUBMIT_REASON_NONE, .known_bits = 0,
                                        .is_error = 0, .rows = 1, .text = core_str_from_cstr("known")};
        submit_ask_answer(run->call, &known, run->out);
        return;
    }
    submit_ask_emit_stored(run, &fields);
}

static uint8_t submit_ask_check_id_item(const submit_ask_run *run, submit_ask_known_ctx *ctx,
                                        const json_value_t *item, uint32_t bit) {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t dedup_hash[SOURCES_HASH_BYTES];
    core_str_t value = {NULL, 0};
    if (!json_get_str(item, &value)) return SOURCES_SUBMIT_REASON_DIGEST;
    if (!submit_ask_parse_sha256_hex(value, ext_id_hash)) return SOURCES_SUBMIT_REASON_DIGEST;
    if (!submit_ask_dedup_hash(ctx->site, ext_id_hash, dedup_hash)) return SOURCES_SUBMIT_REASON_FIELD;
    if (submit_ask_dedup_seen(run->book, dedup_hash)) ctx->bits |= (1U << bit);
    return SOURCES_SUBMIT_REASON_NONE;
}

static bool submit_ask_collect_known_bits(const submit_ask_run *run, const json_value_t *ids,
                                          submit_ask_known_ctx *ctx) {
    size_t count = json_len(ids);
    ctx->bits = 0;
    for (size_t index = 0; index < count; index++) {
        uint32_t bit = 0;
        uint8_t problem;
        if (!submit_ask_narrow_u32(index, &bit)) return false;
        problem = submit_ask_check_id_item(run, ctx, json_at(ids, index), bit);
        if (problem != SOURCES_SUBMIT_REASON_NONE) {
            submit_ask_refuse(run, problem, true);
            return false;
        }
        ctx->text[index] = (ctx->bits & (1U << bit)) != 0 ? '1' : '0';
    }
    ctx->text[count] = '\0';
    return true;
}

static bool submit_ask_read_known_args(const submit_ask_run *run, core_str_t *site,
                                       const json_value_t **ids) {
    args_known(run->reader, &submit_ask_known_keys);
    if (args_failing(run->reader)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    if (!submit_ask_read_site(run, site)) return false;
    if (args_presence(run->reader, &submit_ask_ids_field, ids) != ARGS_GIVEN ||
        json_type(*ids) != JSON_ARRAY) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return false;
    }
    if (json_len(*ids) > SOURCES_SUBMIT_KNOWN_MAX) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_BATCH, true);
        return false;
    }
    return true;
}

void submit_ask_handle_known(const submit_ask_run *run) {
    submit_ask_known_ctx ctx;
    const json_value_t *ids = NULL;
    uint16_t rows = 0;
    submit_ask_answer_spec spec;
    memset(&ctx, 0, sizeof ctx);
    if (!submit_ask_read_known_args(run, &ctx.site, &ids)) return;
    if (!submit_ask_collect_known_bits(run, ids, &ctx)) return;
    if (!submit_ask_narrow_u16(json_len(ids), &rows)) return;
    spec = (submit_ask_answer_spec){.outcome = SOURCES_SUBMIT_OUTCOME_BITS,
                                    .reason = SOURCES_SUBMIT_REASON_NONE, .known_bits = ctx.bits,
                                    .is_error = 0, .rows = rows,
                                    .text = (core_str_t){ctx.text, json_len(ids)}};
    submit_ask_answer(run->call, &spec, run->out);
}
