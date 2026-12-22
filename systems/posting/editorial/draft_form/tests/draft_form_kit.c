#include "systems/posting/editorial/draft_form/tests/draft_form_kit.h"

#include <string.h>

draft_form_kit draft_form_kit_now;

int64_t draft_form_kit_utc(draft_form_kit_when when) {
    int64_t day = posting_zone_day_from_civil(when.year, when.month, when.day);
    return day * 86400 + (int64_t)when.hour * 3600 + (int64_t)when.minute * 60;
}

draft_text_slice draft_form_kit_slice(const char *text, size_t cap) {
    return (draft_text_slice){text, strlen(text), cap};
}

static void draft_form_kit_ticket_of(const void *context, uint8_t index, draft_text_ticket *out) {
    const calendar_ticket_row *row = &draft_form_kit_now.tickets[index];
    (void)context;
    out->name_en = (draft_text_slice){row->name_en, row->en_len, CALENDAR_TICKET_NAME_EN_MAX};
    out->name_bg = (draft_text_slice){row->name_bg, row->bg_len, CALENDAR_TICKET_NAME_BG_MAX};
    out->row = row;
    out->price = row->price;
    out->per_couple = row->per_couple;
}

static void draft_form_kit_image_of(const void *context, uint8_t index, draft_text_image *out) {
    const calendar_image_row *row = &draft_form_kit_now.images[index];
    (void)context;
    out->variant = (draft_text_slice){row->variant, row->var_len, CALENDAR_IMAGE_VARIANT_MAX};
    out->row = row;
    out->order = row->order;
}

void draft_form_kit_ticket_add(const draft_form_kit_ticket *ticket) {
    draft_text_input *event = &draft_form_kit_now.event;
    calendar_ticket_row *row = &draft_form_kit_now.tickets[event->ticket_count];
    row->price = ticket->price;
    row->per_couple = ticket->per_couple;
    row->en_len = drafting_u8_of(drafting_u32_from_size(strlen(ticket->name_en)));
    row->bg_len = drafting_u8_of(drafting_u32_from_size(strlen(ticket->name_bg)));
    memcpy(row->name_en, ticket->name_en, row->en_len);
    memcpy(row->name_bg, ticket->name_bg, row->bg_len);
    event->has_tickets = 1u;
    event->ticket_count += 1u;
}

void draft_form_kit_image_add(const char *name, uint16_t order) {
    draft_text_input *event = &draft_form_kit_now.event;
    calendar_image_row *row = &draft_form_kit_now.images[event->image_count];
    row->order = order;
    row->var_len = drafting_u8_of(drafting_u32_from_size(strlen(name)));
    memcpy(row->variant, name, row->var_len);
    event->has_images = 1u;
    event->image_count += 1u;
}

void draft_form_kit_variant_add(const char *name) {
    editorial_route_form_set *form = &draft_form_kit_now.form;
    memcpy(form->variants + (size_t)form->variant_count * EDITORIAL_FORM_VARIANT_BYTES, name, strlen(name));
    form->variant_count += 1u;
}

static void draft_form_kit_event(draft_text_input *event) {
    event->has_core = 1u;
    event->has_content = 1u;
    event->start_utc = draft_form_kit_utc((draft_form_kit_when){2026, 11, 8, 16, 0});
    event->end_utc = event->start_utc + 14400;
    event->dj_name_cap = CALENDAR_DJ_NAME_MAX;
    event->ticket_row_bytes = sizeof(calendar_ticket_row);
    event->image_row_bytes = sizeof(calendar_image_row);
    event->ticket_of = draft_form_kit_ticket_of;
    event->image_of = draft_form_kit_image_of;
    event->name = draft_form_kit_slice("Lantern Night", CALENDAR_TEXT_MAX);
    event->slug = draft_form_kit_slice("lantern-night", CALENDAR_TEXT_MAX);
    event->djs = draft_form_kit_slice("DJ Nova\nDJ Kestrel", CALENDAR_DJS_MAX);
    event->short_description_en = draft_form_kit_slice("A quiet evening.", CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    event->short_description_bg = draft_form_kit_slice("Тиха вечер.", CALENDAR_SHORT_DESCRIPTION_BG_MAX);
    event->description_en = draft_form_kit_slice("Paper lamps in every room.", CALENDAR_DESCRIPTION_EN_MAX);
    event->description_bg = draft_form_kit_slice("Хартиени лампи във всяка стая.", CALENDAR_DESCRIPTION_BG_MAX);
    event->dress_code = draft_form_kit_slice("Warm colours.", CALENDAR_DRESS_CODE_MAX);
    event->dress_code_bg = draft_form_kit_slice("Топли цветове.", CALENDAR_DRESS_CODE_BG_MAX);
}

void draft_form_kit_open(uint8_t parts) {
    draft_form_kit *kit = &draft_form_kit_now;
    memset(kit, 0, sizeof *kit);
    draft_form_kit_event(&kit->event);
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"Early bird", "Ранен билет", 1500, 0});
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"Pair", "Двойка", 2505, 1});
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"Guest list", "Списък", 0, 0});
    kit->form = (editorial_route_form_set){.route_id = 1u, .channel = 1u, .enabled = 1u, .parts = parts, .image_max = 1u};
    kit->zone = (posting_zone_setting){.std_offset_s = 7200, .dst_offset_s = 10800, .dst_start_month = 3,
                                       .dst_start_hour_utc = 1, .dst_end_month = 10, .dst_end_hour_utc = 1};
    kit->request = (draft_form_request){.event = &kit->event, .form = &kit->form, .zone = &kit->zone, .lang = {'e', 'n'}};
}

void draft_form_kit_two_languages(const char *first, const char *second) {
    memcpy(draft_form_kit_now.request.lang, first, EDITORIAL_LANG_BYTES);
    memcpy(draft_form_kit_now.form.lang_two, second, EDITORIAL_LANG_BYTES);
}

void draft_form_kit_channel(uint8_t service, uint32_t text_max, uint32_t caption_max) {
    draft_form_kit_now.channel = (editorial_channel_desc){.channel = 1u, .service = service, .text_max_chars = text_max,
                                                          .caption_max_chars = caption_max, .image_max = 1u};
    draft_form_kit_now.request.channel = &draft_form_kit_now.channel;
}

draft_form_status draft_form_kit_build(void) {
    return draft_form_build(&draft_form_kit_now.request, &draft_form_kit_now.room, &draft_form_kit_now.draft);
}
