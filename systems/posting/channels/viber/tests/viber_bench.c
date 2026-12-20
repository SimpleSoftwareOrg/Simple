#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

typedef struct viber_fake_out {
    viber_capture_out *captured;
    unsigned char *scratch;
    uint32_t scratch_cap;
    bool open_slot;
    uint16_t pending_kind;
    uint32_t pending_len;
} viber_fake_out;

typedef struct viber_fake_blob {
    const unsigned char *bytes;
    uint32_t len;
} viber_fake_blob;

static _Alignas(16) unsigned char bench_req_scratch[VIBER_REQUEST_SCRATCH_BYTES];
static _Alignas(16) unsigned char bench_parse_scratch[VIBER_PARSE_SCRATCH_BYTES];

static unsigned char *fake_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    viber_fake_out *ctx = out->host;
    if (ctx->open_slot || len > sizeof ctx->captured->bytes) return NULL;
    ctx->open_slot = true;
    ctx->pending_kind = kind;
    ctx->pending_len = len;
    memset(ctx->captured->bytes, 0, len);
    return ctx->captured->bytes;
}

static void fake_commit(ev_out *out) {
    viber_fake_out *ctx = out->host;
    if (!ctx->open_slot) return;
    ctx->open_slot = false;
    ctx->captured->kind = ctx->pending_kind;
    ctx->captured->len = ctx->pending_len;
    ctx->captured->count += 1;
}

static void *fake_scratch(ev_out *out, uint32_t *bytes) {
    viber_fake_out *ctx = out->host;
    *bytes = ctx->scratch_cap;
    return ctx->scratch;
}

static const unsigned char *fake_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    const viber_fake_blob *ctx = view->host;
    (void)hash;
    if (ctx == NULL || ctx->bytes == NULL || ctx->len == 0) {
        *bytes = 0;
        return NULL;
    }
    *bytes = ctx->len;
    return ctx->bytes;
}

void viber_bench_make_id(uint8_t out_id[16], uint32_t seed) {
    memset(out_id, 0, 16);
    memcpy(out_id, &seed, sizeof seed);
}

void viber_bench_init_desc(editorial_channel_desc *desc) {
    memset(desc, 0, sizeof *desc);
    desc->text_max_chars = 768;
    desc->caption_max_chars = 768;
    desc->image_max_bytes = 1048576;
    desc->media_formats = EDITORIAL_MEDIA_JPEG;
    desc->channel = 2;
    desc->mode = EDITORIAL_MODE_API;
    desc->outcome_class = EDITORIAL_CLASS_RECORD_ONLY;
    desc->service = 2;
    desc->enabled = 1;
    desc->image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS;
    desc->image_max = 1;
    desc->lang_count = 1;
    desc->langs[0] = 'e';
    desc->langs[1] = 'n';
}

static uint8_t bench_u8(size_t val) {
    uint8_t res = 0;
    size_t capped = val <= UINT8_MAX ? val : UINT8_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static uint16_t bench_u16(size_t val) {
    uint16_t res = 0;
    size_t capped = val <= UINT16_MAX ? val : UINT16_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static uint32_t bench_u32(size_t val) {
    uint32_t res = 0;
    size_t capped = val <= UINT32_MAX ? val : UINT32_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

void viber_bench_init_config(viber_config *cfg, bool with_desc, const char *member) {
    memset(cfg, 0, sizeof *cfg);
    if (with_desc) {
        viber_bench_init_desc(&cfg->desc);
        cfg->has_desc = 1;
    }
    if (member != NULL) {
        size_t len = strlen(member);
        size_t copy_len = len <= sizeof cfg->member_id ? len : sizeof cfg->member_id;
        cfg->member_id_bytes = bench_u8(len);
        memcpy(cfg->member_id, member, copy_len);
    }
}

void viber_bench_init_draft_text(viber_draft *draft, uint32_t seed, uint32_t rev, const char *text) {
    size_t len = text != NULL ? strlen(text) : 0;
    size_t copy_len = len <= sizeof draft->text ? len : sizeof draft->text;
    memset(draft, 0, sizeof *draft);
    viber_bench_make_id(draft->pub_id, seed);
    draft->revision = rev;
    draft->text_bytes = bench_u16(len);
    if (copy_len > 0) memcpy(draft->text, text, copy_len);
}

void viber_bench_init_draft_pic(viber_draft *draft, uint32_t seed, const char *caption, const char *url) {
    size_t cap_len = caption != NULL ? strlen(caption) : 0;
    size_t url_len = url != NULL ? strlen(url) : 0;
    size_t copy_url = url_len <= sizeof draft->media ? url_len : sizeof draft->media;
    viber_bench_init_draft_text(draft, seed, 1, caption);
    draft->text_bytes = bench_u16(cap_len);
    draft->image_count = 1;
    draft->media_format = EDITORIAL_MEDIA_JPEG;
    draft->image_size_bytes = 4096;
    draft->media_bytes = bench_u16(url_len);
    if (copy_url > 0) memcpy(draft->media, url, copy_url);
}

void viber_bench_init_go(outcall_go *req, uint32_t seed, uint16_t service, uint16_t operation) {
    channels_call_arg arg;
    memset(req, 0, sizeof *req);
    memset(&arg, 0, sizeof arg);
    viber_bench_make_id(arg.pub_id, seed);
    arg.revision = 1;
    arg.attempt = 1;
    arg.channel = 2;
    req->starts = 1;
    req->start_by_us = 5000000;
    req->deadline_us = 15000000;
    req->call = seed;
    req->service = service;
    req->operation = operation;
    req->budget_ms = 10000;
    req->attempt = 1;
    memcpy(req->arg, &arg, sizeof arg);
}

static core_str_t take_slice(const unsigned char *base, size_t *offset, size_t size) {
    core_str_t view = {(const char *)(base + *offset), size};
    *offset += size;
    return view;
}

void viber_bench_split_request(const unsigned char *payload, uint32_t len, outcall_request *fixed, viber_parts *parts) {
    size_t offset = sizeof *fixed;
    memset(parts, 0, sizeof *parts);
    if (len < sizeof *fixed) return;
    memcpy(fixed, payload, sizeof *fixed);
    parts->method = take_slice(payload, &offset, fixed->method_bytes);
    parts->host = take_slice(payload, &offset, fixed->host_bytes);
    parts->path = take_slice(payload, &offset, fixed->path_bytes);
    parts->content_type = take_slice(payload, &offset, fixed->type_bytes);
    parts->auth = take_slice(payload, &offset, fixed->auth_bytes);
    parts->capture = take_slice(payload, &offset, fixed->capture_bytes);
    parts->body = take_slice(payload, &offset, fixed->body_bytes);
}

static core_str_t fake_secret_lookup(const void *ctx, core_str_t name, bool taken) {
    const core_str_t *secret = ctx;
    if (taken || !core_str_eq(name, core_str_from_cstr("VIBER_AUTH_TOKEN"))) {
        core_str_t empty = {NULL, 0};
        return empty;
    }
    return *secret;
}

bool viber_bench_fill_tpl(core_str_t tpl, core_str_t secret, core_buf_t *out_buf) {
    cred_source src = {.lookup = fake_secret_lookup, .context = &secret, .identity = NULL};
    cred_filled filled;
    memset(&filled, 0, sizeof filled);
    filled.out = out_buf;
    filled.most = CRED_BODY_MAX;
    return cred_fill(tpl, &src, &filled) == CRED_OK;
}

static void setup_request_reads(ev_view_read reads[2], const viber_config *cfg, const viber_draft *draft) {
    reads[0].state = cfg;
    reads[0].bytes = cfg != NULL ? bench_u32(sizeof *cfg) : 0;
    reads[0].reserved = 0;
    reads[1].state = draft;
    reads[1].bytes = draft != NULL ? bench_u32(sizeof *draft) : 0;
    reads[1].reserved = 0;
}

void viber_bench_run_request(const viber_config *cfg, const viber_draft *draft, const outcall_go *req,
                             viber_capture_out *captured) {
    ev_view_read reads[2];
    ev_view view;
    ev_head head;
    viber_fake_out fake = {captured, bench_req_scratch, sizeof bench_req_scratch, false, 0, 0};
    ev_out out = {fake_reserve, fake_commit, fake_scratch, &fake};
    memset(captured, 0, sizeof *captured);
    memset(&view, 0, sizeof view);
    memset(&head, 0, sizeof head);
    setup_request_reads(reads, cfg, draft);
    view.reads = reads;
    view.read_count = 2;
    head.kind = CHANNELS_OUTCALL_GO;
    head.len = sizeof *req;
    head.seq = 77;
    viber_module.handlers[0].handle(&view, &head, (const unsigned char *)req, &out);
}

void viber_bench_run_parse(const outcall_answered *ans, const viber_parse_input *input, viber_capture_out *captured) {
    viber_fake_blob blob_ctx = {input->blob, input->blob_len};
    ev_view view;
    ev_head head;
    viber_fake_out fake = {captured, bench_parse_scratch, sizeof bench_parse_scratch, false, 0, 0};
    ev_out out = {fake_reserve, fake_commit, fake_scratch, &fake};
    memset(captured, 0, sizeof *captured);
    memset(&view, 0, sizeof view);
    memset(&head, 0, sizeof head);
    view.tail = input->tail;
    view.tail_bytes = input->tail_len;
    view.blob = fake_blob;
    view.host = &blob_ctx;
    head.kind = CHANNELS_OUTCALL_ANSWERED;
    head.len = bench_u32(sizeof *ans) + input->tail_len;
    head.seq = 88;
    viber_2_module.handlers[0].handle(&view, &head, (const unsigned char *)ans, &out);
}

void viber_bench_run_parse_raw(const outcall_answered *ans, core_str_t body, viber_capture_out *captured) {
    viber_parse_input input = {(const unsigned char *)body.ptr, bench_u32(body.len), NULL, 0};
    viber_bench_run_parse(ans, &input, captured);
}

bool viber_bench_contains_bytes(const unsigned char *hay, size_t hay_len, const char *needle, size_t needle_len) {
    if (needle_len == 0 || needle_len > hay_len) return false;
    for (size_t idx = 0; idx + needle_len <= hay_len; idx++) {
        if (memcmp(hay + idx, needle, needle_len) == 0) return true;
    }
    return false;
}

void viber_bench_repeat_cyrillic(char *out_buf, size_t count) {
    static const unsigned char cyr_letter[2] = {0xD0, 0x90};
    for (size_t idx = 0; idx < count; idx++) {
        memcpy(out_buf + idx * 2, cyr_letter, sizeof cyr_letter);
    }
    out_buf[count * 2] = '\0';
}
