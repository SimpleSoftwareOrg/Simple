#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"

posting_pictures_list posting_send_pictures_of(const posting_send_facts *facts, const uint8_t event_id[POSTING_BOOK_ID_BYTES]) {
    const posting_event_book_event *event;
    uint32_t slot;
    if (posting_approval_has_no_event(event_id)) return posting_pictures_of(facts->pictures, event_id);
    slot = posting_event_book_find(facts->events, event_id);
    if (slot == PC_NO_SLOT) return (posting_pictures_list){.count = 0};
    event = &facts->events[slot];
    if (event->has_images == 0 || event->images_count > POSTING_EVENT_BOOK_IMAGES) return (posting_pictures_list){.count = 0};
    return (posting_pictures_list){.images = event->images, .count = event->images_count};
}

bool posting_send_picture_out(const posting_send_facts *facts, const posting_content_picture *picture,
                              posting_route_address *dest) {
    posting_route_picture item = {.base = facts->image_base, .stored = picture->stored};
    uint8_t channel = posting_approval_has_no_event(picture->event_id) ? 0u : picture->channel;
    memset(dest, 0, sizeof *dest);
    return posting_pictures_under_base(item.base, item.stored) && posting_route_outgoing(facts->places, channel, &item, dest);
}

void posting_send_count_pictures(const posting_send_facts *facts, const posting_book_post *post, posting_content_pictures *dest) {
    core_str_t urls[POSTING_PICTURES_PER_POST];
    posting_content_picture picture = {.event_id = post->event_id, .channel = post->channel};
    posting_route_address address;
    dest->named = post->image_count;
    dest->ready = 0;
    posting_pictures_addresses(posting_send_pictures_of(facts, post->event_id), post->images, post->image_count, urls);
    for (size_t index = 0; index < POSTING_PICTURES_PER_POST; index++) {
        picture.stored = urls[index];
        if (posting_send_picture_out(facts, &picture, &address)) dest->ready += 1u;
    }
}
