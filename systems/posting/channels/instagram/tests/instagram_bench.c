#include <string.h>

#include "systems/posting/channels/instagram/tests/instagram_bench.h"

const char bench_fake_token[] = "fake-ig-token-not-real-0001";
const char bench_fake_user_id[] = "17840000000000001";
const char bench_fake_image_url[] = "https://cdn.example.invalid/events/poster-01.jpg";

static uint8_t bench_u8(size_t val) {
    uint8_t res = 0;
    size_t cap = val <= UINT8_MAX ? val : UINT8_MAX;
    memcpy(&res, &cap, sizeof res);
    return res;
}

static uint16_t bench_u16(size_t val) {
    uint16_t res = 0;
    size_t cap = val <= UINT16_MAX ? val : UINT16_MAX;
    memcpy(&res, &cap, sizeof res);
    return res;
}

static uint32_t bench_u32(size_t val) {
    uint32_t res = 0;
    size_t cap = val <= UINT32_MAX ? val : UINT32_MAX;
    memcpy(&res, &cap, sizeof res);
    return res;
}

static void copy_ref(char *dst, uint8_t *len_dest, const char *ref) {
    size_t len;
    if (ref == NULL) return;
    len = strlen(ref);
    if (len > INSTAGRAM_CONTAINER_ID_MAX) return;
    memcpy(dst, ref, len);
    *len_dest = bench_u8(len);
}

static void copy_field(char *dst, uint16_t *len_dest, const char *src, size_t max_bytes) {
    size_t len;
    if (src == NULL) return;
    len = strlen(src);
    if (len > max_bytes) return;
    memcpy(dst, src, len);
    *len_dest = bench_u16(len);
}

void bench_init_context(instagram_context *context, const char *image_url, const char *caption) {
    memset(context, 0, sizeof *context);
    context->has_draft = 1;
    copy_field(context->image_url, &context->image_url_bytes, image_url, INSTAGRAM_IMAGE_URL_MAX);
    copy_field(context->caption, &context->caption_bytes, caption, INSTAGRAM_CAPTION_BYTES_MAX);
}

outcall_go bench_make_go(uint16_t operation, uint8_t step, const char *ref) {
    outcall_go event;
    channels_call_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    event.starts = 1;
    event.call = 7;
    event.service = INSTAGRAM_SERVICE;
    event.operation = operation;
    event.budget_ms = 10000;
    event.attempt = 1;
    arg.channel = 5;
    arg.step = step;
    copy_ref(arg.ref, &arg.ref_bytes, ref);
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

ev_head bench_make_head(uint16_t kind, uint64_t seq, int64_t utc) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.seq = seq;
    head.time_us = utc * 1000000;
    return head;
}

instagram_call_record bench_make_record(uint16_t operation, uint8_t step, const char *ref) {
    instagram_call_record record;
    memset(&record, 0, sizeof record);
    record.go_seq = 11;
    record.call = 7;
    record.operation = operation;
    record.step = step;
    copy_ref(record.ref, &record.ref_bytes, ref);
    return record;
}

outcall_answered bench_make_answered(uint64_t go_seq, uint16_t status, uint8_t outcome, uint8_t exchanged) {
    outcall_answered event;
    memset(&event, 0, sizeof event);
    event.go_seq = go_seq;
    event.status = status;
    event.outcome = outcome;
    event.exchanged = exchanged;
    return event;
}

instagram_check_target bench_make_target(int64_t start_utc, const char *prefix, size_t prefix_len) {
    instagram_check_target target;
    memset(&target, 0, sizeof target);
    target.has_target = 1;
    target.start_utc = start_utc;
    if (prefix != NULL && prefix_len <= INSTAGRAM_CHECK_PREFIX_BYTES) {
        memcpy(target.prefix, prefix, prefix_len);
        target.prefix_bytes = bench_u8(prefix_len);
    }
    return target;
}

void bench_split_parts(const outcall_request *fixed, const unsigned char *tail, bench_parts *parts) {
    size_t pos = 0;
    const char *base = (const char *)tail;
    parts->method = (core_str_t){base + pos, fixed->method_bytes};
    pos += fixed->method_bytes;
    parts->host = (core_str_t){base + pos, fixed->host_bytes};
    pos += fixed->host_bytes;
    parts->path_tpl = (core_str_t){base + pos, fixed->path_bytes};
    pos += fixed->path_bytes;
    parts->type = (core_str_t){base + pos, fixed->type_bytes};
    pos += fixed->type_bytes;
    parts->auth_tpl = (core_str_t){base + pos, fixed->auth_bytes};
    pos += fixed->auth_bytes;
    parts->capture_tpl = (core_str_t){base + pos, fixed->capture_bytes};
    pos += fixed->capture_bytes;
    parts->body_tpl = (core_str_t){base + pos, fixed->body_bytes};
}

instagram_refuse_reason bench_build(const instagram_context *context, const outcall_go *event,
                                    bench_request_buf *buf) {
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 42, 1769889600);
    instagram_refuse_reason reason;
    memset(&buf->fixed, 0, sizeof buf->fixed);
    memset(&buf->dest, 0, sizeof buf->dest);
    buf->dest.scratch = &buf->scratch;
    buf->dest.fixed = &buf->fixed;
    buf->dest.tail = buf->tail;
    buf->dest.tail_cap = sizeof buf->tail;
    reason = instagram_build_request(context, &head, event, &buf->dest);
    if (reason == INSTAGRAM_REFUSE_NONE) bench_split_parts(&buf->fixed, buf->tail, &buf->parts);
    return reason;
}

static core_str_t fake_lookup(const void *ctx, core_str_t name, bool taken) {
    const bench_secrets *secrets = ctx;
    if (taken) return (core_str_t){NULL, 0};
    if (secrets->has_token && core_str_eq(name, core_str_from_cstr("IG_ACCESS_TOKEN"))) {
        return core_str_from_cstr(secrets->token);
    }
    return (core_str_t){NULL, 0};
}

static core_str_t fake_identity(const void *ctx, core_str_t name) {
    const bench_secrets *secrets = ctx;
    if (secrets->has_user_id && core_str_eq(name, core_str_from_cstr("IG_USER_ID"))) {
        return core_str_from_cstr(secrets->user_id);
    }
    return (core_str_t){NULL, 0};
}

cred_rc bench_fill_tpl(core_str_t tpl, uint32_t most, const bench_secrets *secrets, bench_fill_dest *dest) {
    core_buf_t buf;
    cred_filled filled;
    cred_source source = {.lookup = fake_lookup, .context = secrets, .identity = fake_identity};
    cred_rc code;
    if (!core_buf_init(&buf, dest->room, dest->room_cap)) return CRED_MALFORMED;
    memset(&filled, 0, sizeof filled);
    filled.out = &buf;
    filled.most = most;
    code = cred_fill(tpl, &source, &filled);
    dest->text = core_buf_str(&buf);
    return code;
}

bool bench_contains(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) return true;
    if (nlen > hay_len) return false;
    for (size_t pos = 0; pos + nlen <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, nlen) == 0) return true;
    }
    return false;
}

size_t bench_fill_cyrillic(char *dst, size_t cap, size_t codepoints) {
    size_t pos = 0;
    for (size_t idx = 0; idx < codepoints; idx++) {
        uint8_t pair[2] = {0xD0u, bench_u8(0x90u + (idx % 32u))};
        if (pos + 2 > cap) return pos;
        memcpy(dst + pos, pair, sizeof pair);
        pos += 2;
    }
    return pos;
}

static unsigned char *host_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    bench_host *host = out->host;
    if (host->open || host->count >= 2 || len > sizeof host->items[0].bytes) return NULL;
    host->items[host->count].kind = kind;
    host->items[host->count].len = len;
    host->open = true;
    return host->items[host->count].bytes;
}

static void host_commit(ev_out *out) {
    bench_host *host = out->host;
    if (!host->open) return;
    host->count++;
    host->open = false;
}

static void *host_scratch(ev_out *out, uint32_t *bytes) {
    bench_host *host = out->host;
    *bytes = host->scratch_bytes;
    return host->scratch;
}

static const unsigned char *host_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    bench_host *host = view->host;
    if (host->blob.ptr == NULL || memcmp(hash, host->blob_hash, EV_BLOB_HASH_BYTES) != 0) return NULL;
    *bytes = bench_u32(host->blob.len);
    return (const unsigned char *)host->blob.ptr;
}

bool bench_host_run_handler(bench_host *host, const ev_module *module, const ev_head *head, const void *payload) {
    ev_view_read reads[2] = {
        {.state = host->context, .bytes = host->context != NULL ? sizeof(instagram_context) : 0},
        {.state = host->calls, .bytes = host->calls != NULL ? sizeof(instagram_calls) : 0},
    };
    ev_view view = {.reads = reads, .read_count = 2, .tail = (const unsigned char *)host->tail.ptr,
                    .tail_bytes = bench_u32(host->tail.len), .blob = host_blob, .host = host};
    ev_out out = {.reserve = host_reserve, .commit = host_commit, .scratch = host_scratch, .host = host};
    host->count = 0;
    host->open = false;
    if (host->scratch_bytes == 0) host->scratch_bytes = sizeof host->scratch;
    for (uint16_t idx = 0; idx < module->handler_count; idx++) {
        if (module->handlers[idx].kind == head->kind) {
            module->handlers[idx].handle(&view, head, payload, &out);
            return true;
        }
    }
    return false;
}

void bench_host_fold(const ev_module *module, void *state, const ev_head *head, const void *payload) {
    for (uint16_t sidx = 0; sidx < module->selector_count; sidx++) {
        const ev_selector *sel = &module->selectors[sidx];
        for (uint16_t fidx = 0; fidx < sel->fold_count; fidx++) {
            if (sel->folds[fidx].kind == head->kind) {
                sel->folds[fidx].fold((unsigned char *)state + sel->offset, head, payload);
            }
        }
    }
}
