#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

const posting_content_event *posting_lines_event(const posting_content_state *content,
                                               const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &content->events[slot];
        if (event->used == 0) continue;
        if (memcmp(event->event_id, event_id, CALENDAR_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static const char *images_why_not(core_str_t base, core_str_t address, bool composed) {
    if (posting_pictures_under_base(base, address)) return NULL;
    if (!composed) return " (no address)";
    if (address.ptr == NULL) return " (will not be sent: no picture of this name is stored)";
    if (base.len == 0) return " (will not be sent: no picture folder is set)";
    return " (will not be sent: its address is outside the picture folder)";
}

static void images_line(posting_view_buf *buf, core_str_t variant, core_str_t address, const char *why_not) {
    posting_view_buf_cstr(buf, "image: ");
    posting_view_buf_plain(buf, variant.ptr, variant.len);
    if (why_not != NULL) {
        posting_view_buf_cstr(buf, why_not);
    } else {
        posting_view_buf_raw(buf, " ", 1u);
        posting_view_buf_plain(buf, address.ptr, address.len);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_lines_append_images(posting_view_buf *buf, const posting_content_state *content,
                                 const uint8_t event_id[EDITORIAL_ID_BYTES], core_str_t images) {
    posting_pictures_list list = posting_content_pictures_of(content, event_id);
    core_str_t base = posting_content_image_base(content);
    bool composed = posting_approval_has_no_event(event_id);
    for (size_t start = 0; start + EDITORIAL_IMAGE_NAME_BYTES <= images.len; start += EDITORIAL_IMAGE_NAME_BYTES) {
        const char *slot = images.ptr + start;
        core_str_t variant = {.ptr = slot, .len = posting_pictures_name_bytes(slot)};
        core_str_t address = posting_pictures_pick(list, variant);
        if (variant.len > 0) images_line(buf, variant, address, images_why_not(base, address, composed));
    }
}
