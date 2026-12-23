#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

static void drafting_view_ticket(const void *context, uint8_t index, draft_text_ticket *target) {
    const drafting_event *event = NULL;
    const calendar_ticket_row *row;
    memcpy(&event, &context, sizeof event);
    row = &event->tickets[index];
    target->name_en = (draft_text_slice){row->name_en, row->en_len, CALENDAR_TICKET_NAME_EN_MAX};
    target->name_bg = (draft_text_slice){row->name_bg, row->bg_len, CALENDAR_TICKET_NAME_BG_MAX};
    target->row = row;
    target->price = row->price;
    target->per_couple = row->per_couple;
}

static void drafting_view_image(const void *context, uint8_t index, draft_text_image *target) {
    const drafting_event *event = NULL;
    const calendar_image_row *row;
    memcpy(&event, &context, sizeof event);
    row = &event->images[index];
    target->variant = (draft_text_slice){row->variant, row->var_len, CALENDAR_IMAGE_VARIANT_MAX};
    target->row = row;
    target->order = row->order;
}

static void drafting_fill_view_core(const drafting_event *event, draft_text_input *target) {
    memcpy(target->event_id, event->event_id, CALENDAR_ID_BYTES);
    target->has_core = event->has_core;
    if (event->has_core == 0) return;
    target->start_utc = event->core.start_utc;
    target->end_utc = event->core.end_utc;
    target->brand = event->core.brand;
    target->extra_brands = event->core.extra_brands;
    target->status = event->core.status;
    target->kind = event->core.kind;
    target->flags = event->core.flags;
}

static void drafting_fill_view_content(const drafting_event *event, draft_text_input *target) {
    target->djs = (draft_text_slice){event->djs, event->djs_bytes, CALENDAR_DJS_MAX};
    target->description_en = (draft_text_slice){event->description_en, event->description_en_bytes,
                                                CALENDAR_DESCRIPTION_EN_MAX};
    target->description_bg = (draft_text_slice){event->description_bg, event->description_bg_bytes,
                                                CALENDAR_DESCRIPTION_BG_MAX};
    target->short_description_en = (draft_text_slice){event->short_description_en,
                                                      event->short_description_en_bytes,
                                                      CALENDAR_SHORT_DESCRIPTION_EN_MAX};
    target->short_description_bg = (draft_text_slice){event->short_description_bg,
                                                      event->short_description_bg_bytes,
                                                      CALENDAR_SHORT_DESCRIPTION_BG_MAX};
    target->dress_code = (draft_text_slice){event->dress_code, event->dress_code_bytes, CALENDAR_DRESS_CODE_MAX};
    target->dress_code_bg = (draft_text_slice){event->dress_code_bg, event->dress_code_bg_bytes,
                                               CALENDAR_DRESS_CODE_BG_MAX};
    target->dj_name_cap = CALENDAR_DJ_NAME_MAX;
}

static void drafting_fill_view_text(const drafting_event *event, draft_text_input *target) {
    target->name = (draft_text_slice){event->name, event->name_len, CALENDAR_TEXT_MAX};
    target->slug = (draft_text_slice){event->slug, event->slug_len, CALENDAR_TEXT_MAX};
    target->has_content = event->has_content;
    if (event->has_content != 0) drafting_fill_view_content(event, target);
}

static void drafting_fill_view_tickets(const drafting_event *event, draft_text_input *target) {
    target->has_tickets = event->has_tickets;
    if (event->has_tickets == 0) return;
    target->ticket_count = event->tickets_count;
    target->ticket_cut = event->tickets_cut;
    target->ticket_row_bytes = sizeof(calendar_ticket_row);
}

static void drafting_fill_view_images(const drafting_event *event, draft_text_input *target) {
    target->has_images = event->has_images;
    if (event->has_images == 0) return;
    target->image_count = event->images_count;
    target->images_cut = event->images_cut;
    target->image_row_bytes = sizeof(calendar_image_row);
}

static void drafting_fill_view_rows(const drafting_event *event, draft_text_input *target) {
    target->context = event;
    target->ticket_of = drafting_view_ticket;
    target->image_of = drafting_view_image;
    drafting_fill_view_tickets(event, target);
    drafting_fill_view_images(event, target);
}

static bool drafting_aim_at(const drafting_event *event, draft_text_input *target, draft_form_aim *aim) {
    if (event == NULL) return false;
    memset(target, 0, sizeof *target);
    drafting_fill_view_core(event, target);
    drafting_fill_view_text(event, target);
    drafting_fill_view_rows(event, target);
    target->cut_mask = drafting_event_cut_mask(event);
    aim->event = target;
    return true;
}

draft_form_status drafting_build(const drafting_event *event, draft_form_aim aim, draft_form_room *room, draft_form_draft *draft) {
    draft_text_input input;
    if (!drafting_aim_at(event, &input, &aim)) return DRAFT_FORM_BAD_REQUEST;
    return room == NULL ? draft_form_check_for(&aim) : draft_form_build_for(&aim, room, draft);
}

bool drafting_source_hash(const drafting_event *event, draft_form_aim aim, uint8_t out[EDITORIAL_HASH_BYTES]) {
    draft_text_input input;
    return drafting_aim_at(event, &input, &aim) && draft_form_source_hash_for(&aim, out);
}

uint16_t drafting_used_fields(const drafting_event *event, draft_form_aim aim, uint8_t image_count) {
    draft_text_input input;
    return drafting_aim_at(event, &input, &aim) ? draft_form_used_fields_for(&aim, image_count) : 0;
}

uint16_t drafting_shown_cuts(const drafting_event *event, draft_form_aim aim, uint8_t image_count, const uint16_t *stored_fields) {
    uint16_t cut;
    uint16_t used;
    uint16_t out = 0;
    uint32_t shown;
    bool exact;
    if (event == NULL) return 0;
    exact = drafting_has_field_lengths(event);
    cut = exact ? drafting_event_cut_mask(event) : drafting_cut_mask_for_lang(event, aim.lang);
    if (stored_fields == NULL && !exact) return cut;
    used = stored_fields != NULL ? *stored_fields : drafting_used_fields(event, aim, image_count);
    shown = (uint32_t)cut & (uint32_t)used;
    memcpy(&out, &shown, sizeof out);
    return out;
}
