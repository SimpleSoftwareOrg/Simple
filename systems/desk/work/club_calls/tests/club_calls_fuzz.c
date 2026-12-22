#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/club_calls/club_calls.h"

typedef struct club_calls_audit_fuzz_builder {
    char *buffer;
    size_t capacity;
    size_t length;
    bool failed;
} club_calls_audit_fuzz_builder;

static _Alignas(8) unsigned char fuzz_scratch[CLUB_PARSE_WORK_BYTES];
static _Alignas(8) unsigned char club_calls_audit_fuzz_tail[CLUB_REQ_TAIL_MAX];
static char club_calls_audit_fuzz_body[20000];
static club_calls_parse_out fuzz_parsed;
static club_calls_state club_calls_audit_fuzz_state;
static char club_calls_audit_fuzz_pack_host[WORK_CLUB_HOST_MAX + 1u];
static char club_calls_audit_fuzz_pack_path[WORK_CLUB_PATH_MAX + 1u];
static char club_calls_audit_fuzz_pack_secret[WORK_CLUB_SECRET_MAX + 1u];

void club_calls_audit_fuzz_event(const uint8_t *data, size_t size, uint8_t control);

static uint8_t club_calls_audit_fuzz_byte(const uint8_t *data, size_t size, size_t offset) {
    return offset < size ? data[offset] : 0u;
}

static uint64_t club_calls_audit_fuzz_u64(const uint8_t *data, size_t size, size_t offset) {
    uint64_t value = club_calls_audit_fuzz_byte(data, size, offset);
    return value * UINT64_C(0x0101010101010101);
}

static void club_calls_fuzz_check_bounds(const club_calls_job *job) {
    if (job->lease_seq == 0u || job->lease_seq > (uint64_t)INT64_MAX) abort();
    if (job->lease_end_utc <= 0 || job->site_id == 0u) abort();
    if (job->flags > 3u || job->text_bytes > 8192u || job->image_count > 4u) abort();
}

static void club_calls_fuzz_check_job(const club_calls_job *job, const uint8_t *done_arg) {
    club_calls_done_arg done;
    club_calls_fuzz_check_bounds(job);
    for (uint8_t index = 0u; index < job->image_count; index++) {
        if (job->images[index].byte_len == 0u || job->images[index].byte_len > 16777216u) abort();
    }
    memcpy(&done, done_arg, sizeof done);
    if (done.verdict != CLUB_VERDICT_JOB) abort();
}

static void club_calls_fuzz_check_out(const club_calls_parse_out *parsed) {
    if (parsed->result.outcome > 10u || parsed->result.http_status > 599u) abort();
    if (parsed->result.retry_after_s > 3600u) abort();
    if (parsed->has_job != 0u) {
        if (parsed->result.outcome != 0u) abort();
        club_calls_fuzz_check_job(&parsed->job, parsed->result.done_arg);
    }
}

static void club_calls_audit_fuzz_builder_start(club_calls_audit_fuzz_builder *builder) {
    builder->buffer = club_calls_audit_fuzz_body;
    builder->capacity = sizeof club_calls_audit_fuzz_body;
    builder->length = 0u;
    builder->failed = false;
}

static void club_calls_audit_fuzz_builder_add(club_calls_audit_fuzz_builder *builder, const char *text) {
    size_t bytes = strlen(text);
    if (builder->failed || builder->length > builder->capacity || bytes > builder->capacity - builder->length) {
        builder->failed = true;
        return;
    }
    memcpy(builder->buffer + builder->length, text, bytes);
    builder->length += bytes;
}

static void club_calls_audit_fuzz_builder_repeat(club_calls_audit_fuzz_builder *builder, char byte, size_t count) {
    if (builder->failed || builder->length > builder->capacity || count > builder->capacity - builder->length) {
        builder->failed = true;
        return;
    }
    memset(builder->buffer + builder->length, byte, count);
    builder->length += count;
}

static void club_calls_audit_fuzz_builder_bytes(club_calls_audit_fuzz_builder *builder,
                                                const uint8_t *data, size_t count) {
    if (builder->failed || builder->length > builder->capacity || count > builder->capacity - builder->length) {
        builder->failed = true;
        return;
    }
    if (count > 0u) memcpy(builder->buffer + builder->length, data, count);
    builder->length += count;
}

static void club_calls_audit_fuzz_builder_escape(club_calls_audit_fuzz_builder *builder, unsigned char byte) {
    static const char hex[] = "0123456789abcdef";
    if (byte == '"' || byte == '\\') {
        char pair[2] = {'\\', (char)byte};
        club_calls_audit_fuzz_builder_bytes(builder, (const uint8_t *)pair, 2u);
        return;
    }
    if (byte < 0x20u || byte >= 0x7fu) {
        char escape[6] = {'\\', 'u', '0', '0', hex[byte >> 4], hex[byte & 15u]};
        club_calls_audit_fuzz_builder_bytes(builder, (const uint8_t *)escape, 6u);
        return;
    }
    char plain = (char)byte;
    club_calls_audit_fuzz_builder_bytes(builder, (const uint8_t *)&plain, 1u);
}

static void club_calls_audit_fuzz_parse_prefix(club_calls_audit_fuzz_builder *builder) {
    club_calls_audit_fuzz_builder_add(builder,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":7,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":3,\\\"flags\\\":1,");
}

static void club_calls_audit_fuzz_parse_raw(club_calls_audit_fuzz_builder *builder,
                                             const uint8_t *data, size_t size) {
    size_t start = size > 8u ? 8u : size;
    size_t count = size > 4008u ? 4000u : size - start;
    club_calls_audit_fuzz_builder_bytes(builder, data + start, count);
}

static void club_calls_audit_fuzz_parse_escaped(club_calls_audit_fuzz_builder *builder,
                                               const uint8_t *data, size_t size) {
    size_t count = size > 520u ? 512u : (size > 8u ? size - 8u : 0u);
    club_calls_audit_fuzz_builder_add(builder,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"");
    for (size_t index = 0u; index < count; index++)
        club_calls_audit_fuzz_builder_escape(builder, club_calls_audit_fuzz_byte(data, size, index + 8u));
    club_calls_audit_fuzz_builder_add(builder, "\"}]}}");
}

static void club_calls_audit_fuzz_parse_inline(club_calls_audit_fuzz_builder *builder,
                                                const uint8_t *data, size_t size) {
    static const size_t text_lengths[] = {0u, 1u, 8191u, 8192u, 8193u};
    size_t count = text_lengths[club_calls_audit_fuzz_byte(data, size, 6u) % 5u];
    club_calls_audit_fuzz_parse_prefix(builder);
    club_calls_audit_fuzz_builder_add(builder, "\\\"text\\\":\\\"");
    club_calls_audit_fuzz_builder_repeat(builder, 'a', count);
    club_calls_audit_fuzz_builder_add(builder, "\\\",\\\"images\\\":[]}\"}]}}");
}

static void club_calls_audit_fuzz_parse_images(club_calls_audit_fuzz_builder *builder,
                                               const uint8_t *data, size_t size) {
    static const char *const image_lengths[] = {"0", "1", "16777215", "16777216", "16777217"};
    uint32_t images = (uint32_t)club_calls_audit_fuzz_byte(data, size, 6u) % 5u;
    const char *image_length = image_lengths[club_calls_audit_fuzz_byte(data, size, 7u) % 5u];
    club_calls_audit_fuzz_parse_prefix(builder);
    club_calls_audit_fuzz_builder_add(builder, "\\\"text\\\":\\\"\\\",\\\"images\\\":[");
    for (uint32_t index = 0u; index < images; index++) {
        if (index != 0u) club_calls_audit_fuzz_builder_add(builder, ",");
        club_calls_audit_fuzz_builder_add(builder,
            "{\\\"hash\\\":\\\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\\\",\\\"bytes\\\":");
        club_calls_audit_fuzz_builder_add(builder, image_length);
        club_calls_audit_fuzz_builder_add(builder, "}");
    }
    club_calls_audit_fuzz_builder_add(builder, "]}\"}]}}");
}

static void club_calls_audit_fuzz_parse_error_body(club_calls_audit_fuzz_builder *builder,
                                                   const uint8_t *data, size_t size) {
    static const char *const errors[] = {
        "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"lease_lost\"}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"job_unknown\"}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"not_allowed\"}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"other\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":true}}"
    };
    club_calls_audit_fuzz_builder_add(builder, errors[club_calls_audit_fuzz_byte(data, size, 6u) % 5u]);
}

static size_t club_calls_audit_fuzz_parse_body(const uint8_t *data, size_t size, uint8_t mode) {
    club_calls_audit_fuzz_builder builder;
    club_calls_audit_fuzz_builder_start(&builder);
    if (mode == 0u) club_calls_audit_fuzz_parse_raw(&builder, data, size);
    else if (mode == 1u) club_calls_audit_fuzz_parse_escaped(&builder, data, size);
    else if (mode == 2u) club_calls_audit_fuzz_parse_inline(&builder, data, size);
    else if (mode == 3u) club_calls_audit_fuzz_parse_images(&builder, data, size);
    else club_calls_audit_fuzz_parse_error_body(&builder, data, size);
    return builder.failed ? 0u : builder.length;
}

static void club_calls_audit_fuzz_parse_normal(const uint8_t *data, size_t size, uint8_t control) {
    static const uint16_t operations[] = {CLUB_OP_CLAIM, CLUB_OP_REPORT, CLUB_OP_RENEW, 0u, 4u};
    static const uint16_t statuses[] = {0u, 200u, 401u, 403u, 413u, 429u, 500u, 503u, 599u, 600u, 201u};
    uint16_t operation = operations[club_calls_audit_fuzz_byte(data, size, 1u) % 5u];
    uint16_t status = statuses[club_calls_audit_fuzz_byte(data, size, 3u) % 11u];
    size_t body_len = club_calls_audit_fuzz_parse_body(data, size, club_calls_audit_fuzz_byte(data, size, 5u) % 5u);
    outcall_answered_headers event = {.go_seq = 1u, .retry_after_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 9u) * 16u,
                                      .body_bytes = (uint32_t)body_len, .status = status,
                                      .outcome = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 2u) % 12u),
                                      .exchanged = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 8u) & 3u)};
    club_calls_parse_in input = {.event = &event, .body = {club_calls_audit_fuzz_body, body_len},
                                 .scratch = fuzz_scratch, .scratch_cap = sizeof fuzz_scratch, .operation = operation};
    bool accepted = club_calls_parse_answer(&input, &fuzz_parsed);
    (void)control;
    if (operation < CLUB_OP_CLAIM || operation > CLUB_OP_MAX) {
        if (accepted) abort();
        return;
    }
    if (!accepted) abort();
    club_calls_fuzz_check_out(&fuzz_parsed);
}

static void club_calls_audit_fuzz_parse_arguments_early(const uint8_t *data, size_t size, uint8_t which) {
    outcall_answered_headers event = {.go_seq = 1u, .status = 200u, .outcome = 0u, .exchanged = 1u};
    club_calls_parse_in input = {.event = &event, .body = {"{}", 2u}, .scratch = fuzz_scratch,
                                 .scratch_cap = sizeof fuzz_scratch, .operation = CLUB_OP_CLAIM};
    bool accepted;
    (void)data;
    (void)size;
    if (which == 0u) accepted = club_calls_parse_answer(NULL, &fuzz_parsed);
    else if (which == 1u) {
        input.event = NULL;
        accepted = club_calls_parse_answer(&input, &fuzz_parsed);
    } else if (which == 2u) accepted = club_calls_parse_answer(&input, NULL);
    else {
        input.scratch = NULL;
        accepted = club_calls_parse_answer(&input, &fuzz_parsed);
    }
    if (accepted) abort();
}

static void club_calls_audit_fuzz_parse_arguments_late(const uint8_t *data, size_t size, uint8_t which) {
    outcall_answered_headers event = {.go_seq = 1u, .status = 200u, .outcome = 0u, .exchanged = 1u};
    club_calls_parse_in input = {.event = &event, .body = {"{}", 2u}, .scratch = fuzz_scratch,
                                 .scratch_cap = sizeof fuzz_scratch, .operation = CLUB_OP_CLAIM};
    bool accepted;
    (void)data;
    (void)size;
    if (which == 0u) input.scratch_cap = CLUB_PARSE_WORK_BYTES - 1u;
    else if (which == 1u) input.operation = 0u;
    else input.operation = 4u;
    accepted = club_calls_parse_answer(&input, &fuzz_parsed);
    if (accepted) abort();
}

static void club_calls_audit_fuzz_parse_arguments(const uint8_t *data, size_t size, uint8_t control) {
    uint8_t which = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 1u) % 7u);
    (void)control;
    if (which < 4u) club_calls_audit_fuzz_parse_arguments_early(data, size, which);
    else club_calls_audit_fuzz_parse_arguments_late(data, size, (uint8_t)(which - 4u));
}

static void club_calls_audit_fuzz_request_text(char *out, uint16_t count,
                                               const uint8_t *data, size_t size) {
    for (uint16_t index = 0u; index < count; index++)
        out[index] = (char)('a' + club_calls_audit_fuzz_byte(data, size, index) % 26u);
}

static void club_calls_audit_fuzz_request_state(const uint8_t *data, size_t size) {
    memset(&club_calls_audit_fuzz_state, 0, sizeof club_calls_audit_fuzz_state);
    club_calls_audit_fuzz_state.config.configured = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 0u) & 1u);
    club_calls_audit_fuzz_state.config.host_bytes = (uint16_t)(1u + club_calls_audit_fuzz_byte(data, size, 2u) % 254u);
    club_calls_audit_fuzz_state.config.path_bytes = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 3u) % 66u);
    club_calls_audit_fuzz_state.config.secret_name_bytes = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 4u) % 66u);
    club_calls_audit_fuzz_state.config.lease_renew_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 5u) * 32u;
    club_calls_audit_fuzz_state.config.budget_ms = (uint16_t)((uint32_t)club_calls_audit_fuzz_byte(data, size, 6u) * 64u);
    club_calls_audit_fuzz_state.config.report_backoff_base_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 7u) * 4u;
    club_calls_audit_fuzz_state.config.report_backoff_max_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 8u) * 16u;
    club_calls_audit_fuzz_request_text(club_calls_audit_fuzz_state.config.host,
                                       club_calls_audit_fuzz_state.config.host_bytes, data, size);
    club_calls_audit_fuzz_request_text(club_calls_audit_fuzz_state.config.path,
                                       club_calls_audit_fuzz_state.config.path_bytes, data, size);
    club_calls_audit_fuzz_state.config.path[0] = '/';
    club_calls_audit_fuzz_request_text(club_calls_audit_fuzz_state.config.secret_name,
                                       club_calls_audit_fuzz_state.config.secret_name_bytes, data, size);
    club_calls_audit_fuzz_state.has_report = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 9u) & 1u);
    club_calls_audit_fuzz_state.report.head.lease_seq = club_calls_audit_fuzz_u64(data, size, 10u);
    club_calls_audit_fuzz_state.report.head.result = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 15u) % 5u);
    club_calls_audit_fuzz_state.report.head.evidence_count = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 19u) % 12u);
    club_calls_audit_fuzz_state.report.head.url_bytes = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 20u) * 8u);
    club_calls_audit_fuzz_state.has_active_job = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 21u) & 1u);
    club_calls_audit_fuzz_state.active_job.lease_seq = club_calls_audit_fuzz_u64(data, size, 22u);
}

static void club_calls_audit_fuzz_request(const uint8_t *data, size_t size, uint8_t control) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event = {.starts = 1u, .call = (uint32_t)club_calls_audit_fuzz_byte(data, size, 11u),
                        .service = (uint16_t)(1u + club_calls_audit_fuzz_byte(data, size, 12u) % 3u),
                        .operation = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 13u) % 5u),
                        .budget_ms = (uint32_t)club_calls_audit_fuzz_byte(data, size, 14u) * 128u};
    ev_head head = {.seq = 1u};
    uint8_t null_built = (uint8_t)(club_calls_audit_fuzz_byte(data, size, 23u) & 8u);
    uint32_t result;
    club_calls_audit_fuzz_request_state(data, size);
    input = (club_calls_req_in){.state = &club_calls_audit_fuzz_state, .head = &head, .event = &event};
    built = (club_calls_req_out){.tail = club_calls_audit_fuzz_tail, .tail_cap = sizeof club_calls_audit_fuzz_tail};
    if (null_built != 0u) result = club_calls_build_request(&input, fuzz_scratch, sizeof fuzz_scratch, NULL);
    else result = club_calls_build_request(&input, fuzz_scratch, sizeof fuzz_scratch, &built);
    if (result > OUTCALL_OUTCOME_NOT_CONFIGURED) abort();
    if (null_built == 0u && result == 0u && built.tail_bytes > sizeof club_calls_audit_fuzz_tail) abort();
    (void)control;
}

static void club_calls_audit_fuzz_pack_text(const uint8_t *data, size_t size) {
    for (size_t index = 0u; index < sizeof club_calls_audit_fuzz_pack_host; index++) {
        club_calls_audit_fuzz_pack_host[index] =
            (char)('a' + club_calls_audit_fuzz_byte(data, size, 8u + index) % 26u);
    }
    for (size_t index = 0u; index < sizeof club_calls_audit_fuzz_pack_path; index++) {
        club_calls_audit_fuzz_pack_path[index] = index == 0u ? '/'
            : (char)('a' + club_calls_audit_fuzz_byte(data, size, 10u + index) % 26u);
    }
    for (size_t index = 0u; index < sizeof club_calls_audit_fuzz_pack_secret; index++) {
        club_calls_audit_fuzz_pack_secret[index] =
            (char)('a' + club_calls_audit_fuzz_byte(data, size, 12u + index) % 26u);
    }
}

static void club_calls_audit_fuzz_pack(const uint8_t *data, size_t size, uint8_t control) {
    static unsigned char pack_buffer[512];
    work_club_config_set header = {0};
    club_calls_config_text parts;
    uint32_t result;
    club_calls_audit_fuzz_pack_text(data, size);
    header.lease_renew_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 1u) * 32u;
    header.report_backoff_base_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 2u) * 4u;
    header.report_backoff_max_s = (uint32_t)club_calls_audit_fuzz_byte(data, size, 3u) * 16u;
    header.host_bytes = club_calls_audit_fuzz_byte(data, size, 4u);
    header.path_bytes = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 5u) % 66u);
    header.secret_name_bytes = (uint16_t)(club_calls_audit_fuzz_byte(data, size, 6u) % 66u);
    header.budget_ms = (uint16_t)((uint32_t)club_calls_audit_fuzz_byte(data, size, 7u) * 64u);
    parts = (club_calls_config_text){.host = {club_calls_audit_fuzz_pack_host, header.host_bytes},
                                     .path = {club_calls_audit_fuzz_pack_path, header.path_bytes},
                                     .secret_name = {club_calls_audit_fuzz_pack_secret, header.secret_name_bytes}};
    if ((club_calls_audit_fuzz_byte(data, size, 0u) & 1u) != 0u) parts.path.len ^= 1u;
    result = club_calls_pack_config(&header, &parts, pack_buffer,
                                    (uint32_t)club_calls_audit_fuzz_byte(data, size, 13u) * 2u);
    if (result > sizeof pack_buffer) abort();
    (void)control;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t mode;
    if (size == 0u) return 0;
    mode = club_calls_audit_fuzz_byte(data, size, 0u) % 5u;
    if (mode == 0u) club_calls_audit_fuzz_parse_normal(data, size, mode);
    else if (mode == 1u) club_calls_audit_fuzz_parse_arguments(data, size, mode);
    else if (mode == 2u) club_calls_audit_fuzz_request(data, size, mode);
    else if (mode == 3u) club_calls_audit_fuzz_pack(data, size, mode);
    else club_calls_audit_fuzz_event(data, size, club_calls_audit_fuzz_byte(data, size, 7u));
    return 0;
}
