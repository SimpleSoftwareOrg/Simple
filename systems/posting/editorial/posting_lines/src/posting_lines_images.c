#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

const posting_content_event *posting_lines_event(const posting_content_state *content,
                                               const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &content->events[slot];
        if (event->used == 0) continue;
        if (memcmp(event->event_id, event_id, CALENDAR_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static const calendar_image_row *images_row(const posting_content_event *event, const char *variant, size_t len) {
    const calendar_image_row *best = NULL;
    if (event == NULL || event->has_images == 0 || event->images_count > CALENDAR_IMAGES_MAX) return NULL;
    for (uint8_t idx = 0; idx < event->images_count; idx++) {
        const calendar_image_row *row = &event->images[idx];
        if (row->var_len != len || memcmp(row->variant, variant, len) != 0) continue;
        if (best == NULL || row->order < best->order) best = row;
    }
    return best;
}

static bool images_https(const char *url, size_t len) {
    static const char prefix[] = "https://";
    size_t start = sizeof prefix - 1u;
    if (len <= start || len > CALENDAR_IMAGE_URL_MAX || memcmp(url, prefix, start) != 0) return false;
    if (url[start] == '/' || url[start] == '?' || url[start] == '#') return false;
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)url[idx];
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

static bool images_under_base(const posting_content_state *content, const char *url, size_t len) {
    size_t base = content->image_base_bytes;
    if (content->has_image_base == 0 || base == 0 || base > POSTING_CONTENT_IMAGE_BASE_MAX) return false;
    if (!images_https(url, len) || len < base) return false;
    if (memcmp(url, content->image_base, base) != 0) return false;
    if (content->image_base[base - 1u] == '/' || len == base) return true;
    return url[base] == '/';
}

static void images_line(posting_view_buf *buf, const posting_content_state *content,
                        const posting_content_event *event, core_str_t variant) {
    const calendar_image_row *row = images_row(event, variant.ptr, variant.len);
    posting_view_buf_cstr(buf, "image: ");
    posting_view_buf_plain(buf, variant.ptr, variant.len);
    if (row != NULL && images_under_base(content, row->url, row->url_len)) {
        posting_view_buf_raw(buf, " ", 1u);
        posting_view_buf_plain(buf, row->url, row->url_len);
    } else {
        posting_view_buf_cstr(buf, " (no address)");
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_lines_append_images(posting_view_buf *buf, const posting_content_state *content,
                                 const uint8_t event_id[EDITORIAL_ID_BYTES], core_str_t images) {
    const posting_content_event *event = posting_lines_event(content, event_id);
    for (size_t start = 0; start + EDITORIAL_IMAGE_NAME_BYTES <= images.len; start += EDITORIAL_IMAGE_NAME_BYTES) {
        const char *slot = images.ptr + start;
        size_t len = 0;
        while (len < EDITORIAL_IMAGE_NAME_BYTES && slot[len] != '\0') len += 1u;
        if (len > 0) images_line(buf, content, event, (core_str_t){slot, len});
    }
}
