#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/pictures/shared/nights/src/nights_internal.h"

static bool content_valid(const calendar_event_content_set *event, ev_bytes tail) {
    uint32_t sum = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes;
    sum += (uint32_t)event->short_description_en_bytes + event->short_description_bg_bytes;
    sum += (uint32_t)event->dress_code_bytes + event->dress_code_bg_bytes;
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES) || nights_filled(event->reserved, sizeof event->reserved)) return false;
    return sum == tail.len;
}

void nights_book_on_content(nights_book *book, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail) {
    if (!content_valid(event, tail)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_night *night = nights_part(book, event->event_id, NIGHTS_HAS_CONTENT);
    if (night == NULL) return;
    memset(night->djs, 0, sizeof night->djs);
    night->djs_bytes = 0;
    if (event->djs_bytes > NIGHTS_DJS) {
        nights_count(&book->unapplied);
    } else if (event->djs_bytes > 0) {
        memcpy(night->djs, tail.bytes, event->djs_bytes);
        night->djs_bytes = event->djs_bytes;
    }
    nights_hash(book, night);
}

static uint8_t content_size_of(const calendar_image_row *row) {
    for (uint32_t index = 0; index < SETS_SIZES; index++) {
        const char *website = sets_sizes[index].website;
        if (row->var_len == 0 || strlen(website) != row->var_len) continue;
        if (memcmp(website, row->variant, row->var_len) == 0) return sets_sizes[index].size;
    }
    return SETS_SIZE_NONE;
}

static void content_keep_row(nights_book *book, nights_night *night, const calendar_image_row *row) {
    if (row->var_len > CALENDAR_IMAGE_VARIANT_MAX || row->url_len < 1 || row->url_len > CALENDAR_IMAGE_URL_MAX) {
        nights_count(&book->unapplied);
        return;
    }
    uint8_t size = content_size_of(row);
    if (size == SETS_SIZE_NONE) return;
    nights_image *image = &night->images[night->image_count];
    if (!sha256_of(row->url, row->url_len, image->hash)) {
        nights_count(&book->unapplied);
        return;
    }
    image->size = size;
    night->image_count++;
}

static bool content_images_valid(const calendar_event_images_set *event, ev_bytes tail) {
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES) || nights_filled(event->reserved, sizeof event->reserved)) return false;
    return event->count <= NIGHTS_IMAGES && tail.len == (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
}

void nights_book_on_images(nights_book *book, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail) {
    if (!content_images_valid(event, tail)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_night *night = nights_part(book, event->event_id, NIGHTS_HAS_IMAGES);
    if (night == NULL) return;
    memset(night->images, 0, sizeof night->images);
    night->image_count = 0;
    for (uint32_t index = 0; index < event->count; index++) {
        calendar_image_row row;
        memcpy(&row, tail.bytes + (size_t)index * CALENDAR_IMAGE_ROW_BYTES, sizeof row);
        content_keep_row(book, night, &row);
    }
}
