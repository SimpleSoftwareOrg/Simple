#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

enum { DRAFT_FORM_DROPS = 6 };

static const uint32_t draft_form_drop_order[DRAFT_FORM_DROPS] = {
    EDITORIAL_FORM_PART_PRICES, EDITORIAL_FORM_PART_FULL, EDITORIAL_FORM_PART_DRESS,
    EDITORIAL_FORM_PART_LINEUP, DRAFT_FORM_PART_LINK, EDITORIAL_FORM_PART_SHORT
};

static bool draft_form_link_valid(core_str_t link) {
    if (link.len == 0) return true;
    if (link.ptr == NULL || link.len > DRAFT_FORM_LINK_MAX) return false;
    if (!core_str_starts_with(link, core_str_from_cstr("https://"))) return false;
    for (size_t index = 0; index < link.len; index++) {
        unsigned char letter = (unsigned char)link.ptr[index];
        if (!core_ascii_visible(letter)) return false;
    }
    return true;
}

static bool draft_form_request_valid(const draft_form_request *request) {
    if (request == NULL || request->event == NULL) return false;
    if (request->event->ticket_of == NULL || request->event->image_of == NULL) return false;
    if (!drafting_valid_lang(request->lang) || !draft_form_link_valid(request->link)) return false;
    return draft_form_removed(request) || editorial_route_form_valid(request->form);
}

static uint32_t draft_form_limit(const draft_form_request *request, bool has_image) {
    const editorial_channel_desc *channel = request->channel;
    uint32_t limit = request->form->text_max_chars;
    uint32_t most;
    if (channel == NULL || (channel->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0) return limit;
    most = has_image && channel->caption_max_chars > 0 ? channel->caption_max_chars : channel->text_max_chars;
    if (limit == 0 || (most > 0 && most < limit)) limit = most;
    return limit;
}

static bool draft_form_find_date(const draft_form_request *request, post_local_date *date) {
    if (request->zone == NULL || !posting_zone_valid(request->zone)) return false;
    if ((request->form->parts & EDITORIAL_FORM_PART_DATE) == 0) return true;
    if (request->event->has_core == 0) return false;
    return posting_zone_local_date(request->zone, request->event->start_utc, date);
}

static bool draft_form_fits(draft_form_page *page, char *text, draft_form_draft *draft) {
    draft_form_writer writer = {.data = text, .room = EDITORIAL_TEXT_MAX, .letters = draft_form_counts_letters(page->request)};
    draft_form_put_page(&writer, page);
    draft->units = writer.units;
    draft->text_bytes = drafting_u16_of(drafting_u32_from_size(writer.used));
    return !writer.full && (draft->limit == 0 || draft->units <= draft->limit);
}

static bool draft_form_page_has(const draft_form_page *page, uint32_t part) {
    draft_form_page other = *page;
    other.bulgarian = !page->bulgarian;
    return draft_form_has_part(page, part) || (draft_form_two_languages(page->request) && draft_form_has_part(&other, part));
}

static bool draft_form_shorten(draft_form_page *page, char *text, draft_form_draft *draft) {
    bool fits = draft_form_fits(page, text, draft);
    uint32_t dropped = 0;
    for (uint32_t step = 0; step < DRAFT_FORM_DROPS && !fits; step++) {
        uint32_t part = draft_form_drop_order[step];
        if (!draft_form_page_has(page, part)) continue;
        page->parts &= ~part;
        dropped |= part;
        fits = draft_form_fits(page, text, draft);
    }
    draft->dropped_parts = drafting_u8_of(dropped);
    return fits && (dropped == 0 || draft->text_bytes > 0);
}

static draft_form_status draft_form_refuse(draft_form_draft *draft, draft_form_status status) {
    memset(draft->images, 0, sizeof draft->images);
    draft->image_count = 0;
    draft->text_bytes = 0;
    draft->used_fields = 0;
    return status;
}

static draft_form_status draft_form_lay_out(draft_form_page *page, char *text, draft_form_draft *draft) {
    const draft_form_request *request = page->request;
    page->parts = request->form->parts;
    if (request->link.len > 0 && page->parts != 0) page->parts |= DRAFT_FORM_PART_LINK;
    draft->limit = draft_form_limit(request, draft->image_count > 0);
    if (!draft_form_find_date(request, &page->date)) return DRAFT_FORM_NO_TIME;
    if (!draft_form_shorten(page, text, draft)) return DRAFT_FORM_TOO_LONG;
    draft->used_fields = draft_form_used(page, draft->image_count);
    return DRAFT_FORM_READY;
}

static draft_form_status draft_form_build_form(const draft_form_request *request, draft_form_room *room,
                                               draft_form_draft *draft) {
    draft_form_page page = {.request = request};
    draft_form_status status = draft_form_lay_out(&page, room->text, draft);
    return status == DRAFT_FORM_READY ? status : draft_form_refuse(draft, status);
}

draft_form_status draft_form_check(const draft_form_request *request) {
    draft_form_page page = {.request = request};
    draft_form_draft draft = {.image_count = 0};
    if (!draft_form_request_valid(request)) return DRAFT_FORM_BAD_REQUEST;
    return draft_form_removed(request) ? DRAFT_FORM_READY : draft_form_lay_out(&page, NULL, &draft);
}

uint16_t draft_form_text_min(const editorial_route_form_set *form) {
    return form != NULL && form->lang_two[0] != 0 ? DRAFT_FORM_TEXT_MIN_TWO : DRAFT_FORM_TEXT_MIN;
}

uint16_t draft_form_used_fields(const draft_form_request *request, uint8_t image_count) {
    draft_form_page page = {.request = request, .parts = EDITORIAL_FORM_PARTS_ALL};
    draft_form_draft draft = {.image_count = image_count};
    if (!draft_form_request_valid(request)) return 0;
    if (!draft_form_removed(request) && draft_form_lay_out(&page, NULL, &draft) == DRAFT_FORM_READY) return draft.used_fields;
    page.parts = draft_form_removed(request) ? EDITORIAL_FORM_PARTS_ALL : request->form->parts;
    page.bulgarian = drafting_is_bg(request->lang);
    return draft_form_used(&page, image_count);
}

static draft_form_status draft_form_build_today(const draft_form_request *request, draft_form_room *room,
                                                draft_form_draft *draft) {
    draft_form_page page = {.request = request, .parts = EDITORIAL_FORM_PARTS_ALL, .bulgarian = drafting_is_bg(request->lang)};
    draft->text_bytes = draft_form_text_of_today(request, room);
    draft->units = draft_form_units((core_str_t){room->text, draft->text_bytes}, draft_form_counts_letters(request));
    draft->used_fields = draft_form_used(&page, draft->image_count);
    return DRAFT_FORM_READY;
}

draft_form_status draft_form_build(const draft_form_request *request, draft_form_room *room, draft_form_draft *out) {
    if (out == NULL) return DRAFT_FORM_BAD_REQUEST;
    memset(out, 0, sizeof *out);
    if (room == NULL || !draft_form_request_valid(request)) return DRAFT_FORM_BAD_REQUEST;
    if (!draft_form_source_hash(request, out->source_hash)) return DRAFT_FORM_BAD_REQUEST;
    out->image_count = draft_form_pick(request, room, out->images);
    if (draft_form_removed(request)) return draft_form_build_today(request, room, out);
    return draft_form_build_form(request, room, out);
}
