#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

static void images_line(posting_view_buf *buf, const posting_view_facts *facts,
                        const posting_content_event *event, core_str_t variant) {
    const calendar_image_row *row = images_row(event, variant.ptr, variant.len);
    posting_view_buf_cstr(buf, "image: ");
    posting_view_buf_plain(buf, variant.ptr, variant.len);
    if (row != NULL && images_under_base(facts->content, row->url, row->url_len)) {
        posting_view_buf_raw(buf, " ", 1u);
        posting_view_buf_plain(buf, row->url, row->url_len);
    } else {
        posting_view_buf_cstr(buf, " (no address)");
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_names_append_images(posting_view_buf *buf, const posting_view_facts *facts,
                                     const posts_entry *entry) {
    const posting_content_event *event = posting_names_event(facts, entry->event_id);
    uint8_t count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : EDITORIAL_IMAGES_MAX;
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = entry->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t len = 0;
        while (len < EDITORIAL_IMAGE_NAME_BYTES && slot[len] != '\0') len += 1u;
        if (len > 0) images_line(buf, facts, event, (core_str_t){slot, len});
    }
}
