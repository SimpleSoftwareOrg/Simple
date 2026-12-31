#include <string.h>

#include "rt/require.h"
#include "systems/posting/channels/instagram/src/instagram_glue.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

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

void bench_init_view(posting_content_view *item, const char *image_url, const char *caption) {
    memset(item, 0, sizeof *item);
    item->pub_id[0] = 0xAAu;
    item->revision = 1u;
    item->channel = 5u;
    item->approved = 1u;
    memcpy(item->lang, "en", 2);
    if (image_url != NULL && strlen(image_url) > 0) {
        size_t ulen = strlen(image_url);
        if (ulen > CALENDAR_IMAGE_URL_MAX) ulen = CALENDAR_IMAGE_URL_MAX;
        item->image_count = 1u;
        item->images[0].has_url = 1u;
        item->images[0].url_len = bench_u16(ulen);
        memcpy(item->images[0].url, image_url, ulen);
    }
    if (caption != NULL) item->text = core_str_from_cstr(caption);
}

void bench_init_carousel_view(posting_content_view *item, const char *caption) {
    static const char *const urls[3] = {
        "https://cdn.example.invalid/events/poster-01.jpg",
        "https://cdn.example.invalid/events/poster-02.jpg",
        "https://cdn.example.invalid/events/poster-03.jpg"
    };
    bench_init_view(item, NULL, caption);
    item->image_count = 3u;
    for (uint8_t index = 0; index < 3u; index++) {
        size_t ulen = strlen(urls[index]);
        item->images[index].has_url = 1u;
        item->images[index].url_len = bench_u16(ulen);
        memcpy(item->images[index].url, urls[index], ulen);
    }
}

void bench_set_user_id(posting_content_view *item, const char *user_id) {
    size_t len = user_id != NULL ? strlen(user_id) : 0;
    memset(&item->route_ids, 0, sizeof item->route_ids);
    if (len == 0 || len > POSTING_CONTENT_ROUTE_ID_BYTES) return;
    item->route_ids.present = 1u;
    item->route_ids.count = 1u;
    item->route_ids.channel = 5u;
    item->route_ids.items[0].kind = EDITORIAL_ROUTE_ID_USER;
    item->route_ids.items[0].len = bench_u8(len);
    memcpy(item->route_ids.items[0].value, user_id, len);
}

static const char *const ig_variants[POSTING_CONTENT_IMAGES_MAX] = {"poster", "wide", "square", "tall"};

static void ig_seed_photo_row(posting_content_event *row, const posting_content_view *item, uint8_t index) {
    const char *variant = ig_variants[index];
    size_t variant_len = strlen(variant);
    row->images[index].var_len = bench_u8(variant_len);
    row->images[index].url_len = item->images[index].url_len;
    memcpy(row->images[index].variant, variant, variant_len);
    memcpy(row->images[index].url, item->images[index].url, item->images[index].url_len);
}

static void ig_seed_photo(posting_content_state *dest, const posting_content_view *item) {
    static const char base[] = "https://cdn.example.invalid/";
    posting_content_post *post = &dest->posts[0];
    posting_content_event *row = &dest->events[0];
    uint8_t count = item->image_count <= POSTING_CONTENT_IMAGES_MAX ? item->image_count : 1u;
    post->image_count = count;
    post->event_id[0] = 0x11u;
    dest->has_image_base = 1u;
    dest->image_base_bytes = 28u;
    memcpy(dest->image_base, base, 28u);
    row->used = 1u;
    row->has_images = 1u;
    row->images_count = count;
    row->event_id[0] = 0x11u;
    for (uint8_t index = 0; index < count; index++) {
        const char *variant = ig_variants[index];
        memcpy(post->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES, variant, strlen(variant));
        ig_seed_photo_row(row, item, index);
    }
}

static void ig_seed_pub(posting_content_state *dest, const posting_content_view *item) {
    posting_content_pub *pub = &dest->pubs[0];
    pub->used = 1u;
    memcpy(pub->pub_id, item->pub_id, EDITORIAL_ID_BYTES);
    pub->post_id[0] = 0xBBu;
    pub->revision = item->revision;
    pub->channel = item->channel;
    pub->order = 1000u;
    dest->places.channel_route_ids[4] = item->route_ids;
}

void bench_load_pc(posting_content_state *dest, const posting_content_view *item) {
    posting_content_post *post = &dest->posts[0];
    uint16_t text_len = item->text.len <= EDITORIAL_TEXT_MAX ? bench_u16(item->text.len) : 0u;
    memset(dest, 0, sizeof *dest);
    post->used = 1u;
    post->post_id[0] = 0xBBu;
    post->revision = item->revision;
    post->channel = item->channel;
    memcpy(post->lang, "en", 2);
    post->state = item->approved != 0 ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT;
    post->has_approval = item->approved;
    post->text_bytes = text_len;
    if (text_len > 0) memcpy(post->text, item->text.ptr, text_len);
    if (item->image_count > 0) ig_seed_photo(dest, item);
    ig_seed_pub(dest, item);
    rigor_require(posting_content_kit_approve_held(dest, post->post_id));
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
    arg.pub_id[0] = 0xAAu;
    arg.revision = 1u;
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

instagram_refuse_reason bench_build(const posting_content_view *item, const outcall_go *event,
                                    bench_request_buf *buf) {
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 42, 1769889600);
    instagram_refuse_reason reason;
    memset(&buf->fixed, 0, sizeof buf->fixed);
    memset(&buf->dest, 0, sizeof buf->dest);
    buf->dest.scratch = &buf->scratch;
    buf->dest.fixed = &buf->fixed;
    buf->dest.tail = buf->tail;
    buf->dest.tail_cap = sizeof buf->tail;
    buf->dest.carousel = buf->carousel;
    reason = instagram_build_request(item, &head, event, &buf->dest);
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

bool ig_bench_contains(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) return true;
    if (nlen > hay_len) return false;
    for (size_t pos = 0; pos + nlen <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, nlen) == 0) return true;
    }
    return false;
}

size_t ig_bench_fill_cyrillic(char *dst, size_t cap, size_t codepoints) {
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

typedef struct bench_dispatch_in {
    const ev_module *module;
    const ev_head *head;
    const void *payload;
} bench_dispatch_in;

static bool bench_host_dispatch(const bench_dispatch_in *call, const ev_view *view, ev_out *out) {
    if (call->module == &instagram_module && call->head->kind == CHANNELS_OUTCALL_GO) {
        outcall_go event;
        memcpy(&event, call->payload, sizeof event);
        instagram_on_go(view, call->head, &event, out);
        return true;
    }
    if (call->module == &instagram_2_module && call->head->kind == CHANNELS_OUTCALL_ANSWERED) {
        outcall_answered event;
        memcpy(&event, call->payload, sizeof event);
        instagram_on_answered(view, call->head, &event, out);
        return true;
    }
    return false;
}

static const ev_out_ops host_out_ops = {.reserve = host_reserve, .commit = host_commit, .scratch = host_scratch};

bool bench_host_run_handler(bench_host *host, const ev_module *module, const ev_head *head, const void *payload) {
    ev_view_read reads[3] = {
        {.state = host->content, .bytes = host->content != NULL ? sizeof(posting_content_state) : 0},
        {.state = host->calls, .bytes = host->calls != NULL ? sizeof(instagram_calls) : 0},
        {.state = host->sends, .bytes = host->sends != NULL ? sizeof(chan_sends_state) : 0},
    };
    ev_view view = {.reads = reads, .read_count = 3, .tail = (const unsigned char *)host->tail.ptr,
                    .tail_bytes = bench_u32(host->tail.len), .blob = host_blob, .host = host};
    ev_out out = {.ops = &host_out_ops, .host = host};
    bench_dispatch_in call = {.module = module, .head = head, .payload = payload};
    host->count = 0;
    host->open = false;
    if (host->scratch_bytes == 0) host->scratch_bytes = sizeof host->scratch;
    return bench_host_dispatch(&call, &view, &out);
}

static void bench_host_fold_item(void *state, const ev_head *head, const void *payload) {
    channels_carousel_item_ready event;
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = (const unsigned char *)payload + fixed, .len = head->len - fixed};
    memcpy(&event, payload, sizeof event);
    instagram_calls_on_carousel_item_ready(state, head, &event, tail);
}

void bench_host_fold(const ev_module *module, void *state, const ev_head *head, const void *payload) {
    if (module != &instagram_2_module) return;
    if (head->kind == CHANNELS_OUTCALL_GO) {
        outcall_go event;
        memcpy(&event, payload, sizeof event);
        instagram_calls_on_go(state, head, &event);
    } else if (head->kind == CHANNELS_OUTCALL_RESULT) {
        outcall_result event;
        memcpy(&event, payload, sizeof event);
        instagram_calls_on_result(state, head, &event);
    } else if (head->kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        instagram_calls_on_started(state, head, &event);
    } else if (head->kind == CHANNELS_CAROUSEL_ITEM_READY) {
        bench_host_fold_item(state, head, payload);
    }
}
