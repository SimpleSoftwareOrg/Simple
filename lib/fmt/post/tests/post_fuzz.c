#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/post/post.h"

enum {
    FUZZ_CANARY_BYTES = 16,
    FUZZ_CANARY = 0xA5,
    FUZZ_OUT_MAX = 8192
};

static char g_fuzz_out_one[FUZZ_OUT_MAX + FUZZ_CANARY_BYTES];
static char g_fuzz_out_two[FUZZ_OUT_MAX + FUZZ_CANARY_BYTES];
static post_event g_fuzz_event;
static post_limits g_fuzz_limits;
static post_image_choice g_fuzz_img_one[16];
static post_image_choice g_fuzz_img_two[16];
static post_ticket_row g_fuzz_tickets[16];
static post_image_row g_fuzz_images[16];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool condition) {
    if (!condition) {
        abort();
    }
}

static bool valid_utf8(const char *bytes, size_t len) {
    unsigned char chunk[4];
    size_t offset = 0;
    while (offset < len) {
        size_t avail = len - offset;
        size_t take = avail > 4u ? 4u : avail;
        size_t step;
        memcpy(chunk, bytes + offset, take);
        step = json_utf8_seq_len(chunk, take);
        if (step == 0 || step > avail) {
            return false;
        }
        offset += step;
    }
    return true;
}

static void check_canary(const char *ptr) {
    size_t index;
    for (index = 0; index < FUZZ_CANARY_BYTES; index++) {
        require((unsigned char)ptr[index] == FUZZ_CANARY);
    }
}

static uint8_t next_byte(const uint8_t *data, size_t size, size_t *cursor) {
    uint8_t value = data[*cursor % size];
    *cursor += 1u;
    return value;
}

static core_str_t slice_from(const uint8_t *data, size_t size, size_t *cursor, size_t max_len) {
    size_t raw_len = next_byte(data, size, cursor);
    size_t len = raw_len % (max_len + 1u);
    size_t start = *cursor % size;
    if (start + len > size) {
        len = size - start;
    }
    *cursor += 1u;
    return (core_str_t){(const char *)data + start, len};
}

static void fill_event(post_event *event, const uint8_t *data, size_t size, size_t *cursor) {
    memset(event, 0, sizeof *event);
    event->name = slice_from(data, size, cursor, POST_NAME_MAX + 4u);
    event->start_local.year = (uint16_t)(1968u + (uint16_t)(next_byte(data, size, cursor) % 240u));
    event->start_local.month = (uint8_t)(next_byte(data, size, cursor) % 14u);
    event->start_local.day = (uint8_t)(next_byte(data, size, cursor) % 33u);
    event->start_local.hour = (uint8_t)(next_byte(data, size, cursor) % 26u);
    event->start_local.minute = (uint8_t)(next_byte(data, size, cursor) % 62u);
    event->start_local.weekday = (uint8_t)(next_byte(data, size, cursor) % 8u);
    event->djs = slice_from(data, size, cursor, 80u);
    event->description_en = slice_from(data, size, cursor, 64u);
    event->description_bg = slice_from(data, size, cursor, 64u);
    event->short_description_en = slice_from(data, size, cursor, 64u);
    event->short_description_bg = slice_from(data, size, cursor, 64u);
    event->dress_code = slice_from(data, size, cursor, 48u);
    event->dress_code_bg = slice_from(data, size, cursor, 48u);
    event->cut_mask = (uint16_t)((uint16_t)next_byte(data, size, cursor) |
                                 ((uint16_t)(next_byte(data, size, cursor) & 3u) << 8u));
}

static void fill_tickets(post_event *event, const uint8_t *data, size_t size, size_t *cursor) {
    uint8_t tcount = (uint8_t)(next_byte(data, size, cursor) % 4u);
    size_t index;
    event->tickets = g_fuzz_tickets;
    event->ticket_count = tcount;
    for (index = 0; index < tcount; index++) {
        core_str_t en_name = slice_from(data, size, cursor, 16u);
        core_str_t bg_name = slice_from(data, size, cursor, 16u);
        memset(&g_fuzz_tickets[index], 0, sizeof g_fuzz_tickets[index]);
        g_fuzz_tickets[index].price = (int64_t)next_byte(data, size, cursor) * 100 - 100;
        g_fuzz_tickets[index].per_couple = (uint8_t)(next_byte(data, size, cursor) % 3u);
        g_fuzz_tickets[index].name_en_len = (uint8_t)en_name.len;
        g_fuzz_tickets[index].name_bg_len = (uint8_t)bg_name.len;
        memcpy(g_fuzz_tickets[index].name_en, en_name.ptr, en_name.len);
        memcpy(g_fuzz_tickets[index].name_bg, bg_name.ptr, bg_name.len);
    }
}

static void fill_images(post_event *event, const uint8_t *data, size_t size, size_t *cursor) {
    uint8_t icount = (uint8_t)(next_byte(data, size, cursor) % 4u);
    size_t index;
    event->images = g_fuzz_images;
    event->image_count = icount;
    for (index = 0; index < icount; index++) {
        core_str_t variant = slice_from(data, size, cursor, 16u);
        core_str_t url = slice_from(data, size, cursor, 32u);
        memset(&g_fuzz_images[index], 0, sizeof g_fuzz_images[index]);
        g_fuzz_images[index].order = next_byte(data, size, cursor);
        g_fuzz_images[index].variant_len = (uint8_t)variant.len;
        g_fuzz_images[index].url_len = (uint16_t)url.len;
        memcpy(g_fuzz_images[index].variant, variant.ptr, variant.len);
        memcpy(g_fuzz_images[index].url, url.ptr, url.len);
    }
}

static void fill_tickets_and_images(post_event *event, const uint8_t *data, size_t size, size_t *cursor) {
    fill_tickets(event, data, size, cursor);
    fill_images(event, data, size, cursor);
}

static void check_text_call(const post_event *event, const post_limits *limits, size_t limit) {
    post_text_result first;
    post_text_result second;
    memset(g_fuzz_out_one, FUZZ_CANARY, sizeof g_fuzz_out_one);
    memset(g_fuzz_out_two, FUZZ_CANARY, sizeof g_fuzz_out_two);
    first = post_format_text(event, limits, g_fuzz_out_one, limit);
    second = post_format_text(event, limits, g_fuzz_out_two, limit);
    require(first.status >= POST_OK && first.status <= POST_ERR_SPACE);
    require(first.status == second.status && first.length == second.length);
    require(first.dropped_parts == second.dropped_parts && first.truncated == second.truncated);
    check_canary(g_fuzz_out_one + limit);
    check_canary(g_fuzz_out_two + limit);
    if (first.status == POST_OK || first.status == POST_UNAPPROVABLE) {
        require(first.length <= limit);
        require(valid_utf8(g_fuzz_out_one, first.length));
        require(first.length == 0 || memcmp(g_fuzz_out_one, g_fuzz_out_two, first.length) == 0);
    }
}

static void check_title_and_images(const post_event *event, const post_limits *limits) {
    size_t title_lim = limits->title_max_bytes;
    post_text_result title_one;
    post_text_result title_two;
    post_image_result img_one;
    post_image_result img_two;
    if (title_lim > 0 && title_lim <= FUZZ_OUT_MAX) {
        memset(g_fuzz_out_one, FUZZ_CANARY, sizeof g_fuzz_out_one);
        memset(g_fuzz_out_two, FUZZ_CANARY, sizeof g_fuzz_out_two);
        title_one = post_format_title(event, limits, g_fuzz_out_one, title_lim);
        title_two = post_format_title(event, limits, g_fuzz_out_two, title_lim);
        require(title_one.status == title_two.status && title_one.length == title_two.length);
        check_canary(g_fuzz_out_one + title_lim);
        if (title_one.status == POST_OK || title_one.status == POST_UNAPPROVABLE) {
            require(title_one.length <= title_lim);
            require(valid_utf8(g_fuzz_out_one, title_one.length));
        }
    }
    img_one = post_pick_images(event, limits, g_fuzz_img_one, 16u);
    img_two = post_pick_images(event, limits, g_fuzz_img_two, 16u);
    require(img_one.status == img_two.status && img_one.count == img_two.count);
    if (img_one.status == POST_OK || img_one.status == POST_UNAPPROVABLE) {
        require(img_one.count <= limits->image_max && img_one.count <= 16u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t cursor = 0;
    size_t limit;
    if (size < 16u) {
        return 0;
    }
    fill_event(&g_fuzz_event, data, size, &cursor);
    fill_tickets_and_images(&g_fuzz_event, data, size, &cursor);
    memset(&g_fuzz_limits, 0, sizeof g_fuzz_limits);
    g_fuzz_limits.language = (uint8_t)(1u + (next_byte(data, size, &cursor) % 2u));
    g_fuzz_limits.show_prices = (uint8_t)(next_byte(data, size, &cursor) % 2u);
    g_fuzz_limits.text_max_bytes = (uint32_t)(1u + (next_byte(data, size, &cursor) % 300u));
    g_fuzz_limits.title_max_bytes = (uint16_t)(1u + (next_byte(data, size, &cursor) % 80u));
    g_fuzz_limits.image_max = (uint8_t)(next_byte(data, size, &cursor) % 6u);
    g_fuzz_limits.image_min = (uint8_t)(next_byte(data, size, &cursor) % (g_fuzz_limits.image_max + 1u));
    g_fuzz_limits.require_variant = (uint8_t)(next_byte(data, size, &cursor) % 2u);
    g_fuzz_limits.accepted_count = 1u;
    g_fuzz_limits.accepted_variants[0] = core_str_from_cstr("portrait");
    limit = g_fuzz_limits.text_max_bytes;
    check_text_call(&g_fuzz_event, &g_fuzz_limits, limit);
    check_title_and_images(&g_fuzz_event, &g_fuzz_limits);
    return 0;
}
