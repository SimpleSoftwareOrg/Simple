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
    if (posting_pictures_under_base(base, address)) return " (will not be sent: its address cannot take the channel's picture prefix)";
    if (!composed) return " (no address)";
    if (address.ptr == NULL) return " (will not be sent: no picture of this name is stored)";
    if (base.len == 0) return " (will not be sent: no picture folder is set)";
    return " (will not be sent: its address is outside the picture folder)";
}

static void images_line(posting_view_buf *buf, const posting_content_state *content, const posting_content_picture *picture,
                        core_str_t variant) {
    bool composed = posting_approval_has_no_event(picture->event_id);
    posting_route_address address;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "image: ");
    posting_view_buf_plain(buf, variant.ptr, variant.len);
    if (posting_content_picture_out(content, picture, &address)) {
        posting_view_buf_raw(buf, " ", 1u);
        posting_view_buf_plain(buf, address.text, address.len);
    } else {
        posting_view_buf_cstr(buf, images_why_not(posting_content_image_base(content), picture->stored, composed));
    }
    posting_lines_put_row_end(buf);
}

void posting_lines_append_images(posting_view_buf *buf, const posting_content_state *content,
                                 const posting_lines_pictures *pictures) {
    posting_pictures_list list = posting_content_pictures_of(content, pictures->event_id);
    core_str_t names = pictures->names;
    for (size_t start = 0; start + EDITORIAL_IMAGE_NAME_BYTES <= names.len; start += EDITORIAL_IMAGE_NAME_BYTES) {
        const char *slot = names.ptr + start;
        core_str_t variant = {.ptr = slot, .len = posting_pictures_name_bytes(slot)};
        posting_content_picture picture = {.event_id = pictures->event_id, .channel = pictures->channel,
                                           .stored = posting_pictures_pick(list, variant)};
        if (variant.len > 0) images_line(buf, content, &picture, variant);
    }
}
