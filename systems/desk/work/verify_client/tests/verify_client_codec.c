#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"

enum {
    VERIFY_CLIENT_BENCH_PATH_OFF = 0,
    VERIFY_CLIENT_BENCH_PATH_CAP = 256,
    VERIFY_CLIENT_BENCH_AUTH_OFF = 256,
    VERIFY_CLIENT_BENCH_AUTH_CAP = 256,
    VERIFY_CLIENT_BENCH_BODY_OFF = 512,
    VERIFY_CLIENT_BENCH_BODY_CAP = 7680,
    VERIFY_CLIENT_BENCH_SCRATCH_NEED = VERIFY_CLIENT_BENCH_BODY_OFF + VERIFY_CLIENT_BENCH_BODY_CAP
};

typedef struct verify_client_piece {
    const char *ptr;
    uint32_t bytes;
} verify_client_piece;

typedef struct verify_client_piece_list {
    const verify_client_piece *items;
    uint32_t count;
} verify_client_piece_list;

typedef struct verify_client_bench_ctx {
    const verify_client_build_input *input;
    unsigned char *scratch;
    uint32_t scratch_bytes;
    verify_client_build_output *out;
    unsigned char *path;
    unsigned char *auth;
    unsigned char *body;
    uint32_t path_len;
    uint32_t auth_len;
    uint32_t body_len;
} verify_client_bench_ctx;

static uint16_t verify_client_bench_u16(uint32_t value) {
    uint16_t out = 0u;
    uint32_t low = value & 0xFFFFu;
    memcpy(&out, &low, sizeof out);
    return out;
}

static uint32_t verify_client_bench_u32(size_t value) {
    uint32_t out = 0u;
    size_t clamped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

static bool verify_client_bench_template(unsigned char *room, uint32_t capacity, uint32_t *out_len,
                                         const verify_client_piece_list *list) {
    core_buf_t buffer;
    cred_writer writer = {0};
    if (!core_buf_init(&buffer, (char *)room, capacity)) return false;
    writer.out = &buffer;
    for (uint32_t index = 0u; index < list->count; index++) {
        const verify_client_piece *piece = &list->items[index];
        core_str_t text;
        if (piece->bytes == 0u) continue;
        text = (core_str_t){piece->ptr, piece->bytes};
        cred_put_literal(&writer, text);
    }
    if (core_buf_overflow(&buffer) || writer.depth != 0u) return false;
    *out_len = verify_client_bench_u32(core_buf_len(&buffer));
    return true;
}

static bool verify_client_bench_append(unsigned char *body, uint32_t *body_len,
                                       const verify_client_piece *pieces, uint32_t count) {
    uint32_t chunk_len = 0u;
    uint32_t used = *body_len <= VERIFY_CLIENT_BENCH_BODY_CAP ? *body_len : VERIFY_CLIENT_BENCH_BODY_CAP;
    verify_client_piece_list list = {.items = pieces, .count = count};
    if (!verify_client_bench_template(body + used, VERIFY_CLIENT_BENCH_BODY_CAP - used, &chunk_len, &list)) {
        return false;
    }
    *body_len = used + chunk_len;
    return true;
}

static bool verify_client_bench_build_path(unsigned char *room, uint32_t *out_len) {
    verify_client_piece piece = {"/v1/question", 12u};
    verify_client_piece_list list = {.items = &piece, .count = 1u};
    return verify_client_bench_template(room, VERIFY_CLIENT_BENCH_PATH_CAP, out_len, &list);
}

static bool verify_client_bench_build_auth(core_str_t secret_name, unsigned char *room, uint32_t *out_len) {
    core_buf_t buffer;
    cred_writer writer = {0};
    if (!core_buf_init(&buffer, (char *)room, VERIFY_CLIENT_BENCH_AUTH_CAP)) return false;
    writer.out = &buffer;
    cred_open(&writer, CRED_GROUP, 0u);
    cred_put_literal(&writer, core_str_from_cstr("Bearer "));
    cred_put_name(&writer, CRED_SECRET, secret_name);
    cred_close(&writer);
    if (core_buf_overflow(&buffer) || writer.depth != 0u) return false;
    *out_len = verify_client_bench_u32(core_buf_len(&buffer));
    return true;
}

static void verify_client_bench_fill_blobs(const verify_client_build_input *input, outcall_request_blobs *fixed) {
    bool preview = input->question->question_kind == WORK_QKIND_PREVIEW;
    fixed->blob_count = preview ? 2u : 1u;
    fixed->blob_encoding[0] = OUTCALL_BLOB_ENC_BASE64;
    fixed->blob_bytes[0] = input->frame->bytes;
    memcpy(fixed->blob_hash, input->frame->hash, WORK_HASH_BYTES);
    if (!preview) return;
    fixed->blob_encoding[1] = OUTCALL_BLOB_ENC_JSON_STRING;
    fixed->blob_bytes[1] = input->field->bytes;
    memcpy(fixed->blob_hash + WORK_HASH_BYTES, input->field->hash, WORK_HASH_BYTES);
}

static bool verify_client_bench_body_preview(const verify_client_build_input *input, outcall_request_blobs *fixed,
                                             unsigned char *body, uint32_t *body_len) {
    verify_client_piece middle[2] = {
        {"\",\"question\":", 13u},
        {input->question->prefix.ptr, verify_client_bench_u32(input->question->prefix.len)}};
    verify_client_piece ending[2] = {
        {input->question->suffix.ptr, verify_client_bench_u32(input->question->suffix.len)},
        {"}", 1u}};
    if (!verify_client_bench_append(body, body_len, middle, 2u)) return false;
    fixed->blob_place[1] = *body_len;
    return verify_client_bench_append(body, body_len, ending, 2u);
}

static bool verify_client_bench_body_step(const verify_client_build_input *input, unsigned char *body,
                                          uint32_t *body_len) {
    verify_client_piece pieces[4] = {
        {"\",\"question\":", 13u},
        {input->question->prefix.ptr, verify_client_bench_u32(input->question->prefix.len)},
        {input->question->suffix.ptr, verify_client_bench_u32(input->question->suffix.len)},
        {"}", 1u}};
    return verify_client_bench_append(body, body_len, pieces, 4u);
}

static bool verify_client_bench_build_body(const verify_client_build_input *input, unsigned char *body,
                                           uint32_t *body_len, outcall_request_blobs *fixed) {
    verify_client_piece first[1] = {{"{\"frame\":\"", 10u}};
    *body_len = 0u;
    if (!verify_client_bench_append(body, body_len, first, 1u)) return false;
    fixed->blob_place[0] = *body_len;
    if (input->question->question_kind == WORK_QKIND_PREVIEW) {
        return verify_client_bench_body_preview(input, fixed, body, body_len);
    }
    return verify_client_bench_body_step(input, body, body_len);
}

static uint32_t verify_client_bench_tail_copy(unsigned char *tail, const verify_client_piece *pieces, uint32_t count) {
    uint32_t offset = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        if (pieces[index].bytes > 0u) memcpy(tail + offset, pieces[index].ptr, pieces[index].bytes);
        offset += pieces[index].bytes;
    }
    return offset;
}

static bool verify_client_bench_parts_fit(uint32_t tail_cap, const verify_client_piece *pieces) {
    uint64_t total = 0u;
    for (uint32_t index = 0u; index < 7u; index++) total += pieces[index].bytes;
    return total <= tail_cap;
}

static bool verify_client_bench_prepare(verify_client_bench_ctx *ctx) {
    if (ctx->scratch == NULL || ctx->out->tail == NULL || ctx->scratch_bytes < VERIFY_CLIENT_BENCH_SCRATCH_NEED) {
        return false;
    }
    ctx->path = ctx->scratch + VERIFY_CLIENT_BENCH_PATH_OFF;
    ctx->auth = ctx->scratch + VERIFY_CLIENT_BENCH_AUTH_OFF;
    ctx->body = ctx->scratch + VERIFY_CLIENT_BENCH_BODY_OFF;
    if (!verify_client_bench_build_path(ctx->path, &ctx->path_len)) return false;
    if (!verify_client_bench_build_auth(ctx->input->secret_name, ctx->auth, &ctx->auth_len)) return false;
    verify_client_bench_fill_blobs(ctx->input, &ctx->out->fixed);
    if (!verify_client_bench_build_body(ctx->input, ctx->body, &ctx->body_len, &ctx->out->fixed)) return false;
    ctx->out->fixed.answer_max = 1024u;
    ctx->out->fixed.to_blob = 0u;
    return true;
}

static void verify_client_bench_fill_pieces(const verify_client_bench_ctx *ctx, verify_client_piece *pieces) {
    static const char method[] = "POST";
    static const char host[] = "verifier.test.example";
    static const char type[] = "application/json";
    pieces[0] = (verify_client_piece){method, verify_client_bench_u32(sizeof method - 1u)};
    pieces[1] = (verify_client_piece){host, verify_client_bench_u32(sizeof host - 1u)};
    pieces[2] = (verify_client_piece){(const char *)ctx->path, ctx->path_len};
    pieces[3] = (verify_client_piece){type, verify_client_bench_u32(sizeof type - 1u)};
    pieces[4] = (verify_client_piece){(const char *)ctx->auth, ctx->auth_len};
    pieces[5] = (verify_client_piece){NULL, 0u};
    pieces[6] = (verify_client_piece){(const char *)ctx->body, ctx->body_len};
}

static void verify_client_bench_set_lengths(verify_client_bench_ctx *ctx, const verify_client_piece *pieces) {
    ctx->out->fixed.method_bytes = verify_client_bench_u16(pieces[0].bytes);
    ctx->out->fixed.host_bytes = verify_client_bench_u16(pieces[1].bytes);
    ctx->out->fixed.path_bytes = verify_client_bench_u16(ctx->path_len);
    ctx->out->fixed.type_bytes = verify_client_bench_u16(pieces[3].bytes);
    ctx->out->fixed.auth_bytes = verify_client_bench_u16(ctx->auth_len);
    ctx->out->fixed.capture_bytes = 0u;
    ctx->out->fixed.body_bytes = ctx->body_len;
}

static bool verify_client_bench_finish(verify_client_bench_ctx *ctx) {
    verify_client_piece pieces[7];
    verify_client_bench_fill_pieces(ctx, pieces);
    verify_client_bench_set_lengths(ctx, pieces);
    if (!verify_client_bench_parts_fit(ctx->out->tail_cap, pieces)) return false;
    ctx->out->tail_bytes = verify_client_bench_tail_copy(ctx->out->tail, pieces, 7u);
    return true;
}

static bool verify_client_bench_build(const verify_client_build_input *input, unsigned char *scratch,
                                      uint32_t scratch_bytes, verify_client_build_output *out) {
    verify_client_bench_ctx ctx = {.input = input, .scratch = scratch, .scratch_bytes = scratch_bytes, .out = out};
    if (!verify_client_bench_prepare(&ctx)) return false;
    return verify_client_bench_finish(&ctx);
}

static bool verify_client_bench_parse_digits(core_str_t body, size_t *offset, uint32_t *out_value) {
    uint32_t value = 0u;
    size_t count = 0u;
    while (*offset < body.len) {
        unsigned char byte = (unsigned char)body.ptr[*offset];
        uint32_t digit;
        if (byte < 48u || byte > 57u) break;
        digit = (uint32_t)(byte - 48u);
        if (count >= 10u || value > (UINT32_MAX - digit) / 10u) return false;
        value = value * 10u + digit;
        count += 1u;
        *offset += 1u;
    }
    if (count == 0u) return false;
    *out_value = value;
    return true;
}

static bool verify_client_bench_parse_lit(core_str_t body, size_t *offset, const char *literal) {
    size_t length = strlen(literal);
    if (*offset > body.len || length > body.len - *offset) return false;
    if (memcmp(body.ptr + *offset, literal, length) != 0) return false;
    *offset += length;
    return true;
}

static bool verify_client_bench_parse_field(core_str_t body, size_t *offset, const char *prefix,
                                            uint32_t *value) {
    if (!verify_client_bench_parse_lit(body, offset, prefix)) return false;
    return verify_client_bench_parse_digits(body, offset, value);
}

static bool verify_client_bench_parse_refused(core_str_t body, size_t *offset, uint8_t *refused) {
    char refused_char;
    if (*offset >= body.len) return false;
    refused_char = body.ptr[*offset];
    if (refused_char != '0' && refused_char != '1') return false;
    *offset += 1u;
    *refused = refused_char == '1' ? 1u : 0u;
    if (*offset >= body.len || body.ptr[*offset] != '\n') return false;
    *offset += 1u;
    return true;
}

static bool verify_client_bench_parse_header(core_str_t body, size_t *offset, verify_client_parse_output *out) {
    if (body.ptr == NULL || body.len == 0u) return false;
    if (!verify_client_bench_parse_field(body, offset, "in=", &out->tokens_in)) return false;
    if (!verify_client_bench_parse_field(body, offset, " out=", &out->tokens_out)) return false;
    if (!verify_client_bench_parse_lit(body, offset, " refused=")) return false;
    return verify_client_bench_parse_refused(body, offset, &out->refused);
}

static bool verify_client_bench_parse_body(const verify_client_parse_input *input, verify_client_parse_output *out) {
    core_str_t body = input->body;
    size_t offset = 0u;
    if (!verify_client_bench_parse_header(body, &offset, out)) return false;
    out->reply = (core_str_t){offset < body.len ? body.ptr + offset : NULL, body.len - offset};
    return true;
}

static bool verify_client_bench_parse_answer(const verify_client_parse_input *input, verify_client_parse_output *out) {
    memset(out, 0, sizeof *out);
    return verify_client_bench_parse_body(input, out);
}

static const verify_client_codec verify_client_bench_codec = {
    .build_request = verify_client_bench_build,
    .parse_answer = verify_client_bench_parse_answer,
};

const verify_client_codec *verify_client_bench_scripted_codec(void) {
    return &verify_client_bench_codec;
}

