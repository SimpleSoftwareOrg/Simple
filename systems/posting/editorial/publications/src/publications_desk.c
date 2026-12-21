#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "systems/posting/editorial/publications/src/publications_glue.h"

static core_str_t pub_desk_slice(const char *ptr, uint16_t len, uint16_t max_len) {
    return (ptr == NULL || len == 0u || len > max_len) ? (core_str_t){NULL, 0u} : (core_str_t){ptr, len};
}
static bool pub_desk_is_bg(const char lang[EDITORIAL_LANG_BYTES]) { return lang[0] == 'b' && lang[1] == 'g'; }
static void pub_desk_fill_content(const drafting_event *event, bool use_bg, posting_desk_json_fields *fields) {
    if (event->has_content == 0u) return;
    fields->lineup = pub_desk_slice(event->djs, event->djs_bytes, CALENDAR_DJS_MAX);
    if (use_bg) {
        fields->short_text = pub_desk_slice(event->short_description_bg, event->short_description_bg_bytes, CALENDAR_SHORT_DESCRIPTION_BG_MAX);
        fields->dress_code = pub_desk_slice(event->dress_code_bg, event->dress_code_bg_bytes, CALENDAR_DRESS_CODE_BG_MAX);
        return;
    }
    fields->short_text = pub_desk_slice(event->short_description_en, event->short_description_en_bytes, CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    fields->dress_code = pub_desk_slice(event->dress_code, event->dress_code_bytes, CALENDAR_DRESS_CODE_MAX);
}
static void pub_desk_copy_local(const rules_local_time *src, post_local_date *dst) {
    dst->year = src->year; dst->month = src->month; dst->day = src->day;
    dst->hour = src->hour; dst->minute = src->minute; dst->weekday = src->weekday; dst->reserved = 0u;
}
static void pub_desk_fill_times(const rules_state *rules, const drafting_event *event, posting_desk_json_fields *fields) {
    rules_zone_set zone = {0}; rules_local_time local;
    if (event->has_core == 0u) return;
    if (rules != NULL && rules->zone_set != 0u) zone = rules->zone;
    if (!rules_utc_to_local(&zone, event->core.start_utc, &local)) return;
    pub_desk_copy_local(&local, &fields->start_local); fields->has_start_local = 1u;
    if (event->core.end_utc > event->core.start_utc && rules_utc_to_local(&zone, event->core.end_utc, &local)) {
        pub_desk_copy_local(&local, &fields->end_local); fields->has_end_local = 1u; } }
static void pub_desk_fill_one_ticket(const calendar_ticket_row *row, bool use_bg, posting_desk_json_ticket *dst) {
    const char *label = use_bg ? row->name_bg : row->name_en;
    uint8_t raw_len = use_bg ? row->bg_len : row->en_len;
    uint8_t max_len = use_bg ? CALENDAR_TICKET_NAME_BG_MAX : CALENDAR_TICKET_NAME_EN_MAX;
    dst->name = (raw_len > 0u && raw_len <= max_len) ? (core_str_t){label, raw_len} : (core_str_t){NULL, 0u};
    dst->price = row->price; dst->per_couple = row->per_couple;
}
static void pub_desk_fill_tickets(const drafting_event *event, bool use_bg, posting_desk_json_ticket *tickets, posting_desk_json_fields *fields) {
    uint8_t count = event->tickets_count;
    if (tickets == NULL || event->has_tickets == 0u || count == 0u || count > CALENDAR_TICKETS_MAX) return;
    for (uint8_t idx = 0u; idx < count; idx++) pub_desk_fill_one_ticket(&event->tickets[idx], use_bg, &tickets[idx]);
    fields->tickets = tickets; fields->ticket_count = count;
}
static void pub_desk_fill_event(const publications_desk_sources *sources, const drafting_event *event, bool use_bg, posting_desk_json_fields *fields) {
    if (event->name_len > 0u && event->name_len <= CALENDAR_TEXT_MAX) fields->title = (core_str_t){event->name, event->name_len};
    pub_desk_fill_content(event, use_bg, fields);
    pub_desk_fill_times(sources->rules, event, fields);
    pub_desk_fill_tickets(event, use_bg, sources->tickets, fields);
}
static bool pub_desk_sources_ok(const publications_desk_sources *sources) {
    return sources != NULL && sources->posts != NULL && sources->work != NULL && sources->work_cap != 0u;
}
bool publications_check_desk_post(const publications_desk_sources *sources, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                  posting_desk_json_result *out_result, uint8_t *out_images) {
    const posts_entry *entry; const drafting_event *event; posting_desk_json_fields fields = {0};
    if (!pub_desk_sources_ok(sources) || post_id == NULL || out_result == NULL) return false;
    entry = posts_find(sources->posts, post_id);
    if (entry == NULL) return false;
    if (out_images != NULL) *out_images = entry->image_count;
    fields.body_text = posts_text_of(sources->posts, post_id);
    event = sources->drafting != NULL ? drafting_event_find(sources->drafting, entry->event_id) : NULL;
    if (event != NULL) pub_desk_fill_event(sources, event, pub_desk_is_bg(entry->lang), &fields);
    *out_result = posting_desk_json_build(&fields, sources->work, sources->work_cap);
    return true;
}
