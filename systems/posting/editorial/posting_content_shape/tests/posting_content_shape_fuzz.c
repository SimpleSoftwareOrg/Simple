#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_content_shape/posting_content_shape.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    PCSHAPE_FUZZ_OUT_MAX = 8192,
    PCSHAPE_FUZZ_CANARY_BYTES = 16,
    PCSHAPE_FUZZ_WORK_ROWS = 16,
    PCSHAPE_FUZZ_IMAGES_CAP = 16
};

typedef struct pcshape_fuzz_ctx {
    const uint8_t *data;
    size_t size;
    size_t cursor;
} pcshape_fuzz_ctx;

static posting_content_state pcshape_fuzz_state;
static posting_content_shape_req pcshape_fuzz_req;
static posting_content_shape_out pcshape_fuzz_out;
static post_event pcshape_fuzz_event;
static post_limits pcshape_fuzz_limits;
static post_ticket_row pcshape_fuzz_ticket_work[PCSHAPE_FUZZ_WORK_ROWS];
static post_image_row pcshape_fuzz_image_work[PCSHAPE_FUZZ_WORK_ROWS];
static post_image_choice pcshape_fuzz_images[PCSHAPE_FUZZ_IMAGES_CAP];
static char pcshape_fuzz_title[PCSHAPE_FUZZ_OUT_MAX + PCSHAPE_FUZZ_CANARY_BYTES];
static char pcshape_fuzz_text[PCSHAPE_FUZZ_OUT_MAX + PCSHAPE_FUZZ_CANARY_BYTES];
static uint8_t pcshape_fuzz_pub_id[EDITORIAL_ID_BYTES];
static const posting_content_shape_out pcshape_fuzz_zero_out = {0};

static void pcshape_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t pcshape_fuzz_byte(pcshape_fuzz_ctx *ctx) {
    uint8_t value = ctx->data[ctx->cursor % ctx->size];
    ctx->cursor += 1u;
    return value;
}

static uint16_t pcshape_fuzz_u16(pcshape_fuzz_ctx *ctx) {
    uint16_t low = pcshape_fuzz_byte(ctx);
    uint16_t high = pcshape_fuzz_byte(ctx);
    return (uint16_t)(low | (uint16_t)(high << 8u));
}

static uint32_t pcshape_fuzz_u32(pcshape_fuzz_ctx *ctx) {
    uint32_t value = 0;
    for (uint32_t shift = 0; shift < 32u; shift += 8u) {
        value |= (uint32_t)pcshape_fuzz_byte(ctx) << shift;
    }
    return value;
}

static int64_t pcshape_fuzz_i64(pcshape_fuzz_ctx *ctx) {
    uint64_t raw = 0;
    int64_t value = 0;
    for (uint32_t shift = 0; shift < 64u; shift += 8u) {
        raw |= (uint64_t)pcshape_fuzz_byte(ctx) << shift;
    }
    memcpy(&value, &raw, sizeof value);
    return value;
}

static void pcshape_fuzz_fill_text(pcshape_fuzz_ctx *ctx, char *dest, size_t cap, uint16_t len) {
    size_t count = len < cap ? (size_t)len : cap;
    memset(dest, 0, cap);
    for (size_t idx = 0; idx < count; idx++) {
        dest[idx] = (char)pcshape_fuzz_byte(ctx);
    }
}

static void pcshape_fuzz_set_id(uint8_t dest[EDITORIAL_ID_BYTES], uint8_t marker) {
    memset(dest, 0, EDITORIAL_ID_BYTES);
    dest[0] = marker;
}

static void pcshape_fuzz_reset_used(void) {
    memset(&pcshape_fuzz_state.pubs[0], 0, sizeof pcshape_fuzz_state.pubs[0]);
    memset(&pcshape_fuzz_state.posts[0], 0, sizeof pcshape_fuzz_state.posts[0]);
    memset(&pcshape_fuzz_state.events[0], 0, sizeof pcshape_fuzz_state.events[0]);
    memset(&pcshape_fuzz_state.channels[0], 0, sizeof pcshape_fuzz_state.channels[0]);
    memset(&pcshape_fuzz_state.zone, 0, sizeof pcshape_fuzz_state.zone);
    memset(pcshape_fuzz_state.image_base, 0, sizeof pcshape_fuzz_state.image_base);
    pcshape_fuzz_state.has_image_base = 0;
    pcshape_fuzz_state.image_base_bytes = 0;
    pcshape_fuzz_state.has_zone = 0;
    memset(&pcshape_fuzz_req, 0, sizeof pcshape_fuzz_req);
    memset(&pcshape_fuzz_out, 0, sizeof pcshape_fuzz_out);
    memset(&pcshape_fuzz_event, 0, sizeof pcshape_fuzz_event);
    memset(&pcshape_fuzz_limits, 0, sizeof pcshape_fuzz_limits);
    memset(pcshape_fuzz_images, 0, sizeof pcshape_fuzz_images);
    memset(pcshape_fuzz_pub_id, 0, sizeof pcshape_fuzz_pub_id);
}

static void pcshape_fuzz_setup_ids(void) {
    posting_content_pub *pub = &pcshape_fuzz_state.pubs[0];
    posting_content_post *post = &pcshape_fuzz_state.posts[0];
    posting_content_event *event = &pcshape_fuzz_state.events[0];
    posting_content_channel *chan = &pcshape_fuzz_state.channels[0];
    pcshape_fuzz_set_id(pub->pub_id, 0x33u);
    pcshape_fuzz_set_id(pub->post_id, 0x11u);
    memcpy(pcshape_fuzz_pub_id, pub->pub_id, EDITORIAL_ID_BYTES);
    pub->used = 1;
    pub->revision = 1;
    pub->channel = 1;
    pcshape_fuzz_set_id(post->post_id, 0x11u);
    pcshape_fuzz_set_id(post->event_id, 0x22u);
    post->used = 1;
    post->revision = 1;
    post->channel = 1;
    pcshape_fuzz_set_id(event->event_id, 0x22u);
    event->used = 1;
    chan->has_desc = 1;
    chan->desc.channel = 1;
    chan->desc.enabled = 1;
}

static void pcshape_fuzz_setup_post(pcshape_fuzz_ctx *ctx) {
    posting_content_post *post = &pcshape_fuzz_state.posts[0];
    post->lang[0] = (char)pcshape_fuzz_byte(ctx);
    post->lang[1] = (char)pcshape_fuzz_byte(ctx);
    post->image_count = (uint8_t)(pcshape_fuzz_byte(ctx) % 5u);
    for (size_t idx = 0; idx < sizeof post->images; idx++) {
        post->images[idx] = (char)pcshape_fuzz_byte(ctx);
    }
}

static void pcshape_fuzz_setup_core(pcshape_fuzz_ctx *ctx) {
    posting_content_event *event = &pcshape_fuzz_state.events[0];
    event->has_name = (uint8_t)(pcshape_fuzz_byte(ctx) & 1u);
    event->name_len = pcshape_fuzz_byte(ctx);
    pcshape_fuzz_fill_text(ctx, event->name, sizeof event->name, event->name_len);
    event->has_core = (uint8_t)(pcshape_fuzz_byte(ctx) & 1u);
    event->start_utc = pcshape_fuzz_i64(ctx);
    event->end_utc = pcshape_fuzz_i64(ctx);
}

static void pcshape_fuzz_setup_contents(pcshape_fuzz_ctx *ctx) {
    posting_content_event *event = &pcshape_fuzz_state.events[0];
    event->djs_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->djs, sizeof event->djs, event->djs_bytes);
    event->description_en_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->description_en, sizeof event->description_en, event->description_en_bytes);
    event->description_bg_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->description_bg, sizeof event->description_bg, event->description_bg_bytes);
    event->short_description_en_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->short_description_en, sizeof event->short_description_en,
                           event->short_description_en_bytes);
    event->short_description_bg_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->short_description_bg, sizeof event->short_description_bg,
                           event->short_description_bg_bytes);
    event->dress_code_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->dress_code, sizeof event->dress_code, event->dress_code_bytes);
    event->dress_code_bg_bytes = pcshape_fuzz_u16(ctx);
    pcshape_fuzz_fill_text(ctx, event->dress_code_bg, sizeof event->dress_code_bg, event->dress_code_bg_bytes);
    event->cut_fields = pcshape_fuzz_u16(ctx);
}

static void pcshape_fuzz_setup_tickets(pcshape_fuzz_ctx *ctx) {
    posting_content_event *event = &pcshape_fuzz_state.events[0];
    uint8_t count;
    event->tickets_count = pcshape_fuzz_byte(ctx);
    event->tickets_cut = pcshape_fuzz_byte(ctx);
    count = event->tickets_count <= CALENDAR_TICKETS_MAX ? event->tickets_count : 0;
    for (uint8_t idx = 0; idx < count; idx++) {
        posting_event_ticket *row = &event->tickets[idx];
        row->price = pcshape_fuzz_i64(ctx);
        row->per_couple = pcshape_fuzz_byte(ctx);
        row->en_len = pcshape_fuzz_byte(ctx);
        row->bg_len = pcshape_fuzz_byte(ctx);
        pcshape_fuzz_fill_text(ctx, row->name_en, sizeof row->name_en, row->en_len);
        pcshape_fuzz_fill_text(ctx, row->name_bg, sizeof row->name_bg, row->bg_len);
    }
}

static void pcshape_fuzz_setup_images(pcshape_fuzz_ctx *ctx) {
    posting_content_event *event = &pcshape_fuzz_state.events[0];
    uint8_t count;
    event->images_count = pcshape_fuzz_byte(ctx);
    event->images_cut = pcshape_fuzz_byte(ctx);
    count = event->images_count <= CALENDAR_IMAGES_MAX ? event->images_count : 0;
    for (uint8_t idx = 0; idx < count; idx++) {
        posting_pictures_image *row = &event->images[idx];
        row->order = pcshape_fuzz_u16(ctx);
        row->var_len = pcshape_fuzz_byte(ctx);
        row->url_len = pcshape_fuzz_u16(ctx);
        pcshape_fuzz_fill_text(ctx, row->variant, sizeof row->variant, row->var_len);
        pcshape_fuzz_fill_text(ctx, row->url, sizeof row->url, row->url_len);
    }
}

static void pcshape_fuzz_setup_zone_base(pcshape_fuzz_ctx *ctx) {
    posting_content_state *state = &pcshape_fuzz_state;
    int32_t offset = (int32_t)(pcshape_fuzz_byte(ctx) % 33u) * 1800 - 28800;
    uint16_t base_len = pcshape_fuzz_u16(ctx);
    state->has_zone = (uint8_t)(pcshape_fuzz_byte(ctx) & 1u);
    state->zone.std_offset_s = offset;
    state->zone.dst_offset_s = offset;
    state->has_image_base = (uint8_t)(pcshape_fuzz_byte(ctx) & 1u);
    if (base_len > POSTING_CONTENT_IMAGE_BASE_MAX) base_len = 0;
    state->image_base_bytes = base_len;
    if (base_len > 0) pcshape_fuzz_fill_text(ctx, state->image_base, sizeof state->image_base, base_len);
}

static void pcshape_fuzz_setup_channel(pcshape_fuzz_ctx *ctx) {
    posting_content_channel *chan = &pcshape_fuzz_state.channels[0];
    chan->has_desc = (uint8_t)(pcshape_fuzz_byte(ctx) & 1u);
    chan->desc.flags = pcshape_fuzz_u16(ctx);
    chan->desc.text_max_chars = pcshape_fuzz_u32(ctx);
    chan->desc.caption_max_chars = pcshape_fuzz_u32(ctx);
    chan->desc.title_max_chars = pcshape_fuzz_u16(ctx);
    chan->desc.image_min = pcshape_fuzz_byte(ctx);
    chan->desc.image_max = pcshape_fuzz_byte(ctx);
}

static void pcshape_fuzz_setup_req(pcshape_fuzz_ctx *ctx) {
    posting_content_shape_req *req = &pcshape_fuzz_req;
    req->text_buf = (pcshape_fuzz_byte(ctx) & 8u) != 0 ? pcshape_fuzz_text : NULL;
    req->text_cap = pcshape_fuzz_u32(ctx) % (PCSHAPE_FUZZ_OUT_MAX + 1u);
    req->title_buf = (pcshape_fuzz_byte(ctx) & 8u) != 0 ? pcshape_fuzz_title : NULL;
    req->title_cap = pcshape_fuzz_u32(ctx) % (PCSHAPE_FUZZ_OUT_MAX + 1u);
    req->images = (pcshape_fuzz_byte(ctx) & 8u) != 0 ? pcshape_fuzz_images : NULL;
    req->images_cap = pcshape_fuzz_byte(ctx) % 20u;
    req->ticket_work = (pcshape_fuzz_byte(ctx) & 8u) != 0 ? pcshape_fuzz_ticket_work : NULL;
    req->ticket_work_cap = pcshape_fuzz_byte(ctx) % 18u;
    req->image_work = (pcshape_fuzz_byte(ctx) & 8u) != 0 ? pcshape_fuzz_image_work : NULL;
    req->image_work_cap = pcshape_fuzz_byte(ctx) % 18u;
    req->show_prices = pcshape_fuzz_byte(ctx);
    req->require_variant = pcshape_fuzz_byte(ctx);
    req->event_work = &pcshape_fuzz_event;
    req->limits_work = &pcshape_fuzz_limits;
}

static void pcshape_fuzz_apply_lookup(uint8_t mode) {
    if (mode == 1) pcshape_fuzz_pub_id[0] ^= 0x80u;
    if (mode == 2) pcshape_fuzz_state.posts[0].used = 0;
    if (mode == 3) pcshape_fuzz_state.pubs[0].revision = 2;
    if (mode == 4) pcshape_fuzz_state.events[0].used = 0;
}

static void pcshape_fuzz_mark_canaries(void) {
    if (pcshape_fuzz_req.text_buf != NULL) {
        for (size_t idx = 0; idx < PCSHAPE_FUZZ_CANARY_BYTES; idx++) {
            pcshape_fuzz_text[pcshape_fuzz_req.text_cap + idx] = (char)0xA5;
        }
    }
    if (pcshape_fuzz_req.title_buf != NULL) {
        for (size_t idx = 0; idx < PCSHAPE_FUZZ_CANARY_BYTES; idx++) {
            pcshape_fuzz_title[pcshape_fuzz_req.title_cap + idx] = (char)0xA5;
        }
    }
}

static void pcshape_fuzz_check_canary(const char *buf, size_t cap) {
    for (size_t idx = 0; idx < PCSHAPE_FUZZ_CANARY_BYTES; idx++) {
        pcshape_fuzz_require((unsigned char)buf[cap + idx] == 0xA5u);
    }
}

static size_t pcshape_fuzz_utf8_need(unsigned char lead) {
    if (lead < 0x80u) return 1;
    if (lead < 0xC2u) return 0;
    if (lead < 0xE0u) return 2;
    if (lead <= 0xEFu) return 3;
    if (lead >= 0xF0u && lead <= 0xF4u) return 4;
    return 0;
}

static bool pcshape_fuzz_utf8_second_ok(unsigned char lead, unsigned char second) {
    if ((second & 0xC0u) != 0x80u) return false;
    if (lead == 0xE0u) return second >= 0xA0u;
    if (lead == 0xEDu) return second <= 0x9Fu;
    if (lead == 0xF0u) return second >= 0x90u;
    if (lead == 0xF4u) return second <= 0x8Fu;
    return true;
}

static bool pcshape_fuzz_utf8_seq(const char *bytes, size_t avail, size_t *used) {
    unsigned char lead = (unsigned char)bytes[0];
    size_t need = pcshape_fuzz_utf8_need(lead);
    if (need == 0 || need > avail) return false;
    if (need == 1) {
        *used = 1;
        return true;
    }
    if (!pcshape_fuzz_utf8_second_ok(lead, (unsigned char)bytes[1])) return false;
    for (size_t idx = 2; idx < need; idx++) {
        if (((unsigned char)bytes[idx] & 0xC0u) != 0x80u) return false;
    }
    *used = need;
    return true;
}

static bool pcshape_fuzz_valid_utf8(const char *bytes, size_t len) {
    size_t offset = 0;
    while (offset < len) {
        size_t used = 0;
        if (!pcshape_fuzz_utf8_seq(bytes + offset, len - offset, &used)) return false;
        offset += used;
    }
    return true;
}

static uint32_t pcshape_fuzz_expected_text_limit(uint8_t has_media) {
    posting_content_channel *chan = &pcshape_fuzz_state.channels[0];
    uint32_t chosen;
    if (chan->has_desc == 0 || (chan->desc.flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0) return 8192;
    chosen = has_media != 0 && chan->desc.caption_max_chars > 0 ? chan->desc.caption_max_chars
                                                              : chan->desc.text_max_chars;
    if (chosen == 0 || chosen > 8192) return 8192;
    return chosen;
}

static uint16_t pcshape_fuzz_expected_title_limit(void) {
    posting_content_channel *chan = &pcshape_fuzz_state.channels[0];
    if (chan->has_desc == 0 || chan->desc.title_max_chars == 0) return 0;
    if (chan->desc.title_max_chars > 8192) return 8192;
    return chan->desc.title_max_chars;
}

static uint8_t pcshape_fuzz_expected_image_max(void) {
    posting_content_channel *chan = &pcshape_fuzz_state.channels[0];
    if (chan->has_desc == 0 || (chan->desc.flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) != 0) return 16;
    if (chan->desc.image_max > 16) return 16;
    return chan->desc.image_max;
}

static bool pcshape_fuzz_status_valid(post_status status) {
    return status >= POST_OK && status <= POST_ERR_SPACE;
}

static void pcshape_fuzz_check_text(void) {
    post_text_result *result = &pcshape_fuzz_out.text_result;
    uint32_t limit = pcshape_fuzz_expected_text_limit(pcshape_fuzz_state.posts[0].image_count > 0);
    pcshape_fuzz_require(pcshape_fuzz_status_valid(result->status));
    pcshape_fuzz_require(pcshape_fuzz_out.has_text == (pcshape_fuzz_req.text_buf != NULL ? 1u : 0u));
    if (result->status != POST_OK && result->status != POST_UNAPPROVABLE) {
        pcshape_fuzz_require(result->length == 0);
        return;
    }
    pcshape_fuzz_require(result->length <= limit);
    pcshape_fuzz_require(result->length <= pcshape_fuzz_req.text_cap);
    pcshape_fuzz_require(pcshape_fuzz_valid_utf8(pcshape_fuzz_text, result->length));
}

static void pcshape_fuzz_check_title(void) {
    post_text_result *result = &pcshape_fuzz_out.title_result;
    uint16_t limit = pcshape_fuzz_expected_title_limit();
    bool called = pcshape_fuzz_req.title_buf != NULL && limit > 0;
    pcshape_fuzz_require(pcshape_fuzz_status_valid(result->status));
    pcshape_fuzz_require(pcshape_fuzz_out.has_title == (called ? 1u : 0u));
    if (!called) return;
    if (result->status != POST_OK && result->status != POST_UNAPPROVABLE) {
        pcshape_fuzz_require(result->length == 0);
        return;
    }
    pcshape_fuzz_require(result->length <= limit);
    pcshape_fuzz_require(result->length <= pcshape_fuzz_req.title_cap);
    pcshape_fuzz_require(pcshape_fuzz_valid_utf8(pcshape_fuzz_title, result->length));
}

static void pcshape_fuzz_check_choice(const post_image_choice *choice) {
    pcshape_fuzz_require(choice->variant_len <= 32);
    pcshape_fuzz_require(choice->url_len <= 256);
    if (choice->url_len > 0) {
        pcshape_fuzz_require(memcmp(choice->url, "https://", 8) == 0);
    }
    if (pcshape_fuzz_state.has_image_base == 0) pcshape_fuzz_require(choice->url_len == 0);
}

static void pcshape_fuzz_check_images(void) {
    post_image_result *result = &pcshape_fuzz_out.image_result;
    uint8_t limit = pcshape_fuzz_expected_image_max();
    bool called = pcshape_fuzz_req.images != NULL && pcshape_fuzz_req.images_cap >= limit;
    pcshape_fuzz_require(pcshape_fuzz_status_valid(result->status));
    pcshape_fuzz_require(pcshape_fuzz_out.has_images == (called ? 1u : 0u));
    if (!called) return;
    if (result->status != POST_OK && result->status != POST_UNAPPROVABLE) {
        pcshape_fuzz_require(result->count == 0);
        return;
    }
    pcshape_fuzz_require(result->count <= limit);
    for (uint8_t idx = 0; idx < result->count; idx++) {
        pcshape_fuzz_check_choice(&pcshape_fuzz_images[idx]);
    }
}

static void pcshape_fuzz_check_success(void) {
    pcshape_fuzz_check_text();
    pcshape_fuzz_check_title();
    pcshape_fuzz_check_images();
    if (pcshape_fuzz_req.text_buf != NULL) pcshape_fuzz_check_canary(pcshape_fuzz_text, pcshape_fuzz_req.text_cap);
    if (pcshape_fuzz_req.title_buf != NULL) {
        pcshape_fuzz_check_canary(pcshape_fuzz_title, pcshape_fuzz_req.title_cap);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pcshape_fuzz_ctx ctx = {.data = data, .size = size, .cursor = 0};
    uint8_t lookup_mode;
    bool valid;
    if (size == 0) return 0;
    pcshape_fuzz_reset_used();
    pcshape_fuzz_setup_ids();
    pcshape_fuzz_setup_core(&ctx);
    pcshape_fuzz_setup_contents(&ctx);
    pcshape_fuzz_setup_tickets(&ctx);
    pcshape_fuzz_setup_images(&ctx);
    pcshape_fuzz_setup_zone_base(&ctx);
    pcshape_fuzz_setup_post(&ctx);
    pcshape_fuzz_setup_channel(&ctx);
    pcshape_fuzz_setup_req(&ctx);
    lookup_mode = (uint8_t)(pcshape_fuzz_byte(&ctx) % 5u);
    pcshape_fuzz_apply_lookup(lookup_mode);
    pcshape_fuzz_mark_canaries();
    valid = posting_content_shape(&pcshape_fuzz_state, pcshape_fuzz_pub_id, &pcshape_fuzz_req, &pcshape_fuzz_out);
    if (valid) {
        pcshape_fuzz_require(lookup_mode == 0);
        pcshape_fuzz_check_success();
    } else {
        pcshape_fuzz_require(lookup_mode != 0);
        pcshape_fuzz_require(memcmp(&pcshape_fuzz_out, &pcshape_fuzz_zero_out, sizeof pcshape_fuzz_out) == 0);
    }
    return 0;
}
