#include <string.h>

#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { DRAFT_FORM_SERVICES = 6 };

static const bool draft_form_letters_of_service[DRAFT_FORM_SERVICES] = {false, false, true, true, true, true};

bool draft_form_removed(const draft_form_request *request) {
    return request->form == NULL || request->form->enabled == 0;
}

bool draft_form_two_languages(const draft_form_request *request) {
    const char *second = request->form->lang_two;
    return second[0] != 0 && drafting_is_bg(second) != drafting_is_bg(request->lang);
}

bool draft_form_counts_letters(const draft_form_request *request) {
    const editorial_channel_desc *channel = request->channel;
    return channel != NULL && channel->service < DRAFT_FORM_SERVICES && draft_form_letters_of_service[channel->service];
}

uint8_t draft_form_image_max(const draft_form_request *request) {
    const editorial_channel_desc *channel = request->channel;
    posting_approval_pictures pictures = {.is_story = request->is_story};
    uint8_t most;
    if (channel == NULL) return request->form->image_max;
    pictures.service = channel->service;
    if ((channel->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0) pictures.set_max = channel->image_max;
    most = posting_approval_pictures_max(&pictures);
    return most < request->form->image_max ? most : request->form->image_max;
}

static core_str_t draft_form_image_name(const char *slots, uint32_t index) {
    core_str_t name = {slots + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES, 0};
    while (name.len < EDITORIAL_IMAGE_NAME_BYTES && name.ptr[name.len] != 0) name.len++;
    return name;
}

static bool draft_form_event_has_image(const draft_text_input *event, core_str_t name) {
    uint8_t count = event->has_images != 0 ? event->image_count : 0;
    draft_text_image image;
    for (uint8_t index = 0; index < count && index < DRAFT_TEXT_IMAGES_MAX; index++) {
        event->image_of(event->context, index, &image);
        if (!drafting_valid_variant(image.variant.bytes, image.variant.len)) continue;
        if (core_str_eq((core_str_t){image.variant.bytes, image.variant.len}, name)) return true;
    }
    return false;
}

static bool draft_form_picked(const char *slots, uint8_t count, core_str_t name) {
    for (uint8_t index = 0; index < count; index++) {
        if (core_str_eq(draft_form_image_name(slots, index), name)) return true;
    }
    return false;
}

static uint8_t draft_form_pick_named(const draft_form_request *request, uint8_t most, char out[EDITORIAL_IMAGES_BYTES]) {
    uint8_t picked = 0;
    memset(out, 0, EDITORIAL_IMAGES_BYTES);
    for (uint8_t index = 0; index < request->form->variant_count && picked < most; index++) {
        core_str_t name = draft_form_image_name(request->form->variants, index);
        if (draft_form_picked(out, picked, name) || !draft_form_event_has_image(request->event, name)) continue;
        memcpy(out + (size_t)picked * EDITORIAL_IMAGE_NAME_BYTES, name.ptr, name.len);
        picked += 1u;
    }
    return picked;
}

uint8_t draft_form_pick(const draft_form_request *request, draft_form_room *room, char out[EDITORIAL_IMAGES_BYTES]) {
    uint8_t most = EDITORIAL_IMAGES_MAX;
    uint8_t picked;
    if (!draft_form_removed(request)) most = draft_form_image_max(request);
    if (!draft_form_removed(request) && request->form->variant_count > 0) return draft_form_pick_named(request, most, out);
    picked = draft_text_select_images(request->event, out, room->image_order);
    if (picked <= most) return picked;
    memset(out + (size_t)most * EDITORIAL_IMAGE_NAME_BYTES, 0, (size_t)(picked - most) * EDITORIAL_IMAGE_NAME_BYTES);
    return most;
}

uint16_t draft_form_language_cut(uint16_t mask, bool bulgarian) {
    uint32_t keep = (uint32_t)POST_CUT_DJS | POST_CUT_TICKETS | POST_CUT_IMAGES;
    if (bulgarian) keep |= (uint32_t)POST_CUT_DESC_BG | POST_CUT_SHORT_BG | POST_CUT_DRESS_BG;
    else keep |= (uint32_t)POST_CUT_DESC_EN | POST_CUT_SHORT_EN | POST_CUT_DRESS_EN;
    return drafting_u16_of(mask & keep);
}

static uint32_t draft_form_used_text(const draft_form_page *page) {
    const draft_text_input *event = page->request->event;
    uint32_t used = 0;
    if (draft_form_has_part(page, EDITORIAL_FORM_PART_SHORT)) used |= (uint32_t)POST_CUT_SHORT_EN | POST_CUT_SHORT_BG;
    if (draft_form_has_part(page, EDITORIAL_FORM_PART_FULL)) used |= (uint32_t)POST_CUT_DESC_EN | POST_CUT_DESC_BG;
    if (draft_form_has_part(page, EDITORIAL_FORM_PART_LINEUP)) used |= POST_CUT_DJS;
    if (draft_form_has_part(page, EDITORIAL_FORM_PART_DRESS)) used |= (uint32_t)POST_CUT_DRESS_EN | POST_CUT_DRESS_BG;
    if ((page->parts & EDITORIAL_FORM_PART_PRICES) != 0 && event->has_tickets != 0 && event->ticket_count > 0) {
        used |= POST_CUT_TICKETS;
    }
    return draft_form_language_cut(drafting_u16_of(used), page->bulgarian);
}

uint16_t draft_form_used(const draft_form_page *page, uint8_t image_count) {
    draft_form_page other = *page;
    bool removed = draft_form_removed(page->request);
    uint32_t used = removed ? draft_form_used_today(page->request->event, page->bulgarian) : draft_form_used_text(page);
    if (!removed && draft_form_two_languages(page->request)) {
        other.bulgarian = !page->bulgarian;
        used |= draft_form_used_text(&other);
    }
    if (image_count > 0) used |= POST_CUT_IMAGES;
    return drafting_u16_of(used);
}
