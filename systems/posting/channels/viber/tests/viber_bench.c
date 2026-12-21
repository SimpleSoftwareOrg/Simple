#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/sha256/sha256.h"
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
static posting_content_state bench_pc_state;
static viber_go_table bench_go_table;

static unsigned char *fake_reserve(ev_out *evout, uint16_t kind, uint32_t len) {
    viber_fake_out *ctx = evout->host;
    if (ctx->open_slot || len > sizeof ctx->captured->bytes) return NULL;
    ctx->open_slot = true;
    ctx->pending_kind = kind;
    ctx->pending_len = len;
    if (kind == CHANNELS_REFUSAL_TEXT && len <= sizeof ctx->captured->refusal_bytes) {
        memset(ctx->captured->refusal_bytes, 0, len);
        return ctx->captured->refusal_bytes;
    }
    memset(ctx->captured->bytes, 0, len);
    return ctx->captured->bytes;
}

static void fake_commit(ev_out *evout) {
    viber_fake_out *ctx = evout->host;
    if (!ctx->open_slot) return;
    ctx->open_slot = false;
    if (ctx->captured->count == 0) ctx->captured->first_kind = ctx->pending_kind;
    if (ctx->pending_kind == CHANNELS_REFUSAL_TEXT) {
        ctx->captured->refusal_len = ctx->pending_len;
    } else {
        ctx->captured->kind = ctx->pending_kind;
        ctx->captured->len = ctx->pending_len;
    }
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

void viber_bench_set_desc(posting_content_view *item, bool with_desc) {
    if (with_desc) {
        viber_bench_init_desc(&item->desc);
        item->has_desc = 1u;
    } else {
        memset(&item->desc, 0, sizeof item->desc);
        item->has_desc = 0u;
    }
}

void viber_bench_set_member(posting_content_view *item, const char *member) {
    memset(&item->route_ids, 0, sizeof item->route_ids);
    if (member == NULL) return;
    size_t len = strlen(member);
    if (len > POSTING_CONTENT_ROUTE_ID_BYTES) len = POSTING_CONTENT_ROUTE_ID_BYTES;
    item->route_ids.present = 1u;
    item->route_ids.count = 1u;
    item->route_ids.channel = VIBER_CHANNEL_SLOT;
    item->route_ids.items[0].kind = EDITORIAL_ROUTE_ID_MEMBER;
    item->route_ids.items[0].len = bench_u8(len);
    if (len > 0) memcpy(item->route_ids.items[0].value, member, len);
}

void viber_bench_set_pic(posting_content_view *item, const char *url) {
    size_t len = url != NULL ? strlen(url) : 0;
    size_t copy_len = len <= CALENDAR_IMAGE_URL_MAX ? len : CALENDAR_IMAGE_URL_MAX;
    item->image_count = 1u;
    item->images[0].has_url = 1u;
    item->images[0].url_len = bench_u16(len);
    if (copy_len > 0) memcpy(item->images[0].url, url, copy_len);
}

void viber_bench_init_view(posting_content_view *item, uint32_t seed, uint32_t rev, const char *text) {
    memset(item, 0, sizeof *item);
    viber_bench_make_id(item->pub_id, seed);
    item->revision = rev;
    item->channel = VIBER_CHANNEL_SLOT;
    item->approved = 1u;
    memcpy(item->lang, "en", 2);
    if (text != NULL) item->text = core_str_from_cstr(text);
}

void viber_bench_init_go(outcall_go *req, uint32_t seed, uint16_t service, uint16_t operation) {
    channels_call_arg arg;
    memset(req, 0, sizeof *req);
    memset(&arg, 0, sizeof arg);
    viber_bench_make_id(arg.pub_id, seed);
    arg.revision = 1;
    arg.attempt = 1;
    arg.channel = 2;
    arg.step = CHANNELS_STEP_SINGLE;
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

static void split_request_headers(const unsigned char *payload, size_t *offset,
                                  const outcall_request_headers *fixed, viber_parts *parts) {
    parts->header_name[0] = take_slice(payload, offset, fixed->header_name_bytes_1);
    parts->header_name[1] = take_slice(payload, offset, fixed->header_name_bytes_2);
    parts->header_name[2] = take_slice(payload, offset, fixed->header_name_bytes_3);
    parts->header_name[3] = take_slice(payload, offset, fixed->header_name_bytes_4);
    parts->header_value[0] = take_slice(payload, offset, fixed->header_value_bytes_1);
    parts->header_value[1] = take_slice(payload, offset, fixed->header_value_bytes_2);
    parts->header_value[2] = take_slice(payload, offset, fixed->header_value_bytes_3);
    parts->header_value[3] = take_slice(payload, offset, fixed->header_value_bytes_4);
}

void viber_bench_split_request(const unsigned char *payload, uint32_t len, outcall_request_headers *fixed,
                               viber_parts *parts) {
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
    split_request_headers(payload, &offset, fixed, parts);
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

static void viber_fill_hash(posting_content_post *post) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[69];
    uint8_t raw_len[2];
    (void)sha256_of(post->text, post->text_bytes, text_digest);
    (void)sha256_of(post->images, (size_t)post->image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest);
    memcpy(raw_len, &post->text_bytes, sizeof raw_len);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = post->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67, post->lang, EDITORIAL_LANG_BYTES);
    (void)sha256_of(joined, sizeof joined, post->approved_hash);
}

static void viber_seed_photo(const posting_content_view *item) {
    static const char base[] = "https://media.example.test/";
    static const char variant[] = "poster";
    posting_content_post *post = &bench_pc_state.posts[0];
    posting_content_event *event_row = &bench_pc_state.events[0];
    post->image_count = item->image_count;
    post->event_id[0] = 0x11u;
    memcpy(post->images, variant, 6u);
    bench_pc_state.has_image_base = 1u;
    bench_pc_state.image_base_bytes = 27u;
    memcpy(bench_pc_state.image_base, base, 27u);
    event_row->used = 1u;
    event_row->has_images = 1u;
    event_row->images_count = 1u;
    event_row->event_id[0] = 0x11u;
    event_row->images[0].var_len = 6u;
    event_row->images[0].url_len = item->images[0].url_len;
    memcpy(event_row->images[0].variant, variant, 6u);
    memcpy(event_row->images[0].url, item->images[0].url, item->images[0].url_len);
}

static void viber_seed_pub(const posting_content_view *item) {
    posting_content_pub *pub = &bench_pc_state.pubs[0];
    pub->used = 1u;
    memcpy(pub->pub_id, item->pub_id, EDITORIAL_ID_BYTES);
    pub->post_id[0] = 0xBBu;
    pub->revision = item->revision;
    pub->channel = item->channel;
    bench_pc_state.channel_route_ids[VIBER_CHANNEL_SLOT - 1u] = item->route_ids;
    if (item->has_desc != 0) {
        bench_pc_state.channels[VIBER_CHANNEL_SLOT - 1u].has_desc = 1u;
        bench_pc_state.channels[VIBER_CHANNEL_SLOT - 1u].desc = item->desc;
    }
}

static void viber_load_pc(const posting_content_view *item) {
    posting_content_post *post = &bench_pc_state.posts[0];
    uint16_t text_len = item->text.len <= EDITORIAL_TEXT_MAX ? bench_u16(item->text.len) : 0u;
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    post->used = 1u;
    post->post_id[0] = 0xBBu;
    post->revision = item->revision;
    post->channel = item->channel;
    memcpy(post->lang, "en", 2);
    post->state = item->approved != 0 ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT;
    post->has_approval = item->approved;
    post->text_bytes = text_len;
    if (text_len > 0) memcpy(post->text, item->text.ptr, text_len);
    if (item->image_count > 0) viber_seed_photo(item);
    viber_fill_hash(post);
    viber_seed_pub(item);
}

void viber_bench_run_request(const posting_content_view *item, const outcall_go *req,
                             viber_capture_out *captured) {
    ev_view_read reads[1];
    ev_view evview = {.reads = reads, .read_count = 1};
    ev_head head = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof *req, .seq = 77};
    viber_fake_out fake = {captured, bench_req_scratch, sizeof bench_req_scratch, false, 0, 0};
    ev_out evout = {fake_reserve, fake_commit, fake_scratch, &fake};
    memset(captured, 0, sizeof *captured);
    if (item != NULL) {
        viber_load_pc(item);
        reads[0] = (ev_view_read){&bench_pc_state, bench_u32(sizeof bench_pc_state), 0};
    } else {
        reads[0] = (ev_view_read){NULL, 0, 0};
    }
    viber_module.handlers[0].handle(&evview, &head, (const unsigned char *)req, &evout);
}

void viber_bench_run_parse_table(const viber_go_table *table, const outcall_answered_headers *ans,
                                 core_str_t body, viber_capture_out *captured) {
    ev_view_read reads[2] = {{&bench_pc_state, bench_u32(sizeof bench_pc_state), 0},
                             {table, bench_u32(sizeof *table), 0}};
    ev_view evview = {.reads = reads, .read_count = 2,
                      .tail = (const unsigned char *)body.ptr, .tail_bytes = bench_u32(body.len)};
    ev_head head = {.kind = CHANNELS_OUTCALL_ANSWERED, .len = bench_u32(sizeof *ans) + bench_u32(body.len), .seq = 88};
    viber_fake_out fake = {captured, bench_parse_scratch, sizeof bench_parse_scratch, false, 0, 0};
    ev_out evout = {fake_reserve, fake_commit, fake_scratch, &fake};
    memset(captured, 0, sizeof *captured);
    viber_2_module.handlers[0].handle(&evview, &head, (const unsigned char *)ans, &evout);
}

void viber_bench_run_parse(const outcall_answered_headers *ans, const viber_parse_input *input,
                           viber_capture_out *captured) {
    viber_fake_blob blob_ctx = {input->blob, input->blob_len};
    ev_view_read reads[2] = {{&bench_pc_state, bench_u32(sizeof bench_pc_state), 0},
                             {&bench_go_table, bench_u32(sizeof bench_go_table), 0}};
    ev_view evview = {.reads = reads, .read_count = 2, .tail = input->tail, .tail_bytes = input->tail_len,
                      .blob = fake_blob, .host = &blob_ctx};
    ev_head head = {.kind = CHANNELS_OUTCALL_ANSWERED, .len = bench_u32(sizeof *ans) + input->tail_len, .seq = 88};
    viber_fake_out fake = {captured, bench_parse_scratch, sizeof bench_parse_scratch, false, 0, 0};
    ev_out evout = {fake_reserve, fake_commit, fake_scratch, &fake};
    memset(&bench_go_table, 0, sizeof bench_go_table);
    bench_go_table.slots[0] = (viber_go_slot){.go_seq = ans->go_seq, .call = 1u, .operation = CHANNELS_OP_SEND,
                                              .channel = VIBER_CHANNEL_SLOT, .used = 1u};
    viber_bench_make_id(bench_go_table.slots[0].pub_id, 99u);
    memset(captured, 0, sizeof *captured);
    viber_2_module.handlers[0].handle(&evview, &head, (const unsigned char *)ans, &evout);
}

void viber_bench_run_parse_raw(const outcall_answered_headers *ans, core_str_t body,
                               viber_capture_out *captured) {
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
