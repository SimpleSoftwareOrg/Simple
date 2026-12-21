#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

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

uint16_t drafting_assemble_text(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                                char out[EDITORIAL_TEXT_MAX], char suffix[256]) {
    draft_text_input input;
    if (event == NULL || lang == NULL || out == NULL || suffix == NULL) return 0;
    memset(&input, 0, sizeof input);
    drafting_fill_view_text(event, &input);
    drafting_fill_view_rows(event, &input);
    input.cut_mask = drafting_cut_mask_for_lang(event, lang);
    return draft_text_assemble(&input, lang, out, suffix);
}

bool drafting_source_hash(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                          uint8_t out[EDITORIAL_HASH_BYTES]) {
    draft_text_input input;
    if (event == NULL || lang == NULL || out == NULL) return false;
    memset(&input, 0, sizeof input);
    drafting_fill_view_core(event, &input);
    drafting_fill_view_text(event, &input);
    drafting_fill_view_rows(event, &input);
    input.cut_mask = drafting_cut_mask_for_lang(event, lang);
    return draft_text_source_hash(&input, lang, out);
}

uint8_t drafting_select_images(const drafting_event *event, char out[EDITORIAL_IMAGES_BYTES],
                               uint8_t ordered[CALENDAR_IMAGES_MAX]) {
    draft_text_input input;
    if (event == NULL) return draft_text_select_images(NULL, out, ordered);
    memset(&input, 0, sizeof input);
    drafting_fill_view_rows(event, &input);
    return draft_text_select_images(&input, out, ordered);
}
