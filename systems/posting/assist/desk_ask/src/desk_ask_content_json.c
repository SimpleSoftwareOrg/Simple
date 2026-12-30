#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"
#include "systems/posting/assist/posting_content_desk/posting_content_desk.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static void desk_ask_cj_put_tickets(posting_desk_json_writer *writer, const posting_content_desk_data *facts) {
    uint8_t count = facts->ticket_count;
    if (facts->tickets == NULL || count == 0u || count > CALENDAR_TICKETS_MAX) return;
    posting_desk_json_open_tickets(writer);
    for (uint8_t idx = 0u; idx < count; idx++) {
        const posting_event_ticket *row = &facts->tickets[idx];
        const char *label = facts->use_bg != 0u ? row->name_bg : row->name_en;
        uint8_t raw_len = facts->use_bg != 0u ? row->bg_len : row->en_len;
        uint8_t max_len = facts->use_bg != 0u ? CALENDAR_TICKET_NAME_BG_MAX : CALENDAR_TICKET_NAME_EN_MAX;
        posting_desk_json_ticket item = {
            .name = (raw_len > 0u && raw_len <= max_len) ? (core_str_t){label, raw_len} : (core_str_t){NULL, 0u},
            .price = row->price, .per_couple = row->per_couple};
        posting_desk_json_put_ticket(writer, idx, &item);
    }
    posting_desk_json_close_tickets(writer);
}

static desk_ask_content_result desk_ask_cj_map_result(const posting_desk_json_result *built) {
    uint8_t status = DESK_ASK_CONTENT_BAD_ARG;
    if (built->status == POSTING_DESK_JSON_OK) status = DESK_ASK_CONTENT_OK;
    if (built->status == POSTING_DESK_JSON_UNTYPEABLE) status = DESK_ASK_CONTENT_UNTYPEABLE;
    if (built->status == POSTING_DESK_JSON_TOO_LONG) status = DESK_ASK_CONTENT_TOO_LONG;
    return (desk_ask_content_result){.status = status,
                                     .bytes = built->bytes,
                                     .untypeable_count = built->untypeable_count,
                                     .field_count = built->field_count};
}

static void desk_ask_cj_fill_fields(const posting_content_desk_data *facts, posting_desk_json_fields *fields) {
    memset(fields, 0, sizeof *fields);
    fields->title = facts->title;
    fields->short_text = facts->short_text;
    fields->body_text = facts->post_text;
    fields->lineup = facts->lineup;
    fields->dress_code = facts->dress_code;
    fields->has_start_local = facts->has_start_local;
    fields->has_end_local = facts->has_end_local;
    fields->start_local = facts->start_local;
    fields->end_local = facts->end_local;
}

desk_ask_content_result desk_ask_build_content_json(const posting_content_state *content,
                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                    char *out, size_t cap) {
    posting_content_desk_data facts;
    posting_desk_json_fields fields;
    posting_desk_json_writer writer;
    posting_desk_json_result built;
    if (content == NULL || pub_id == NULL || out == NULL || cap == 0u) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_BAD_ARG};
    }
    if (!posting_content_desk_facts(content, pub_id, &facts)) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_NOT_FOUND};
    }
    desk_ask_cj_fill_fields(&facts, &fields);
    posting_desk_json_begin(&writer, out, cap);
    posting_desk_json_put_core(&writer, &fields);
    desk_ask_cj_put_tickets(&writer, &facts);
    built = posting_desk_json_finish(&writer);
    return desk_ask_cj_map_result(&built);
}

const char *desk_ask_format_untypeable(uint32_t count, char *buf, size_t cap) {
    return posting_desk_json_format_untypeable(count, buf, cap) > 0u ? buf : "bad_content";
}
