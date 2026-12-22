#include <stdint.h>
#include <string.h>

#include "drafting_audit_fuzz_cases.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX = 1536 };

static unsigned char drafting_audit_fuzz_payload[DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX];
static uint32_t drafting_audit_fuzz_valid_len;
static uint32_t drafting_audit_fuzz_byte(const uint8_t *record, uint32_t index) {
    return record[index % 32u];
}

static uint32_t drafting_audit_fuzz_word(const uint8_t *record, uint32_t index) {
    return drafting_audit_fuzz_byte(record, index) |
           (drafting_audit_fuzz_byte(record, index + 1u) << 8) |
           (drafting_audit_fuzz_byte(record, index + 2u) << 16) |
           (drafting_audit_fuzz_byte(record, index + 3u) << 24);
}
static void drafting_audit_fuzz_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}
static uint32_t drafting_audit_fuzz_length(const uint8_t *record, uint32_t index, uint32_t maximum) {
    uint32_t selector = drafting_audit_fuzz_byte(record, index) % 5u;
    if (selector == 0u) return 0u;
    if (selector == 1u) return 1u;
    if (selector == 2u) return maximum;
    if (selector == 3u) return maximum + 1u;
    return drafting_audit_fuzz_byte(record, index + 1u) % (maximum + 1u);
}

static uint32_t drafting_audit_fuzz_head_len(const uint8_t *record, uint32_t valid_len) {
    uint32_t chosen;
    switch (drafting_audit_fuzz_byte(record, 22) % 4u) {
        case 0: chosen = valid_len > 0u ? valid_len - 1u : 0u; break;
        case 1: chosen = valid_len; break;
        case 2: chosen = valid_len + 1u; break;
        default: chosen = drafting_audit_fuzz_word(record, 23) % DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX; break;
    }
    return chosen > DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX ? DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX : chosen;
}
static uint16_t drafting_audit_fuzz_fold_set(const uint8_t *record) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 3));
    event.start_utc = (int64_t)drafting_audit_fuzz_byte(record, 4) * 100;
    event.end_utc = event.start_utc + (int64_t)(drafting_audit_fuzz_byte(record, 5) % 5u) - 2;
    event.brand = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 10u);
    event.extra_brands = (uint8_t)drafting_audit_fuzz_byte(record, 7);
    event.status = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 6u);
    event.kind = (uint8_t)(drafting_audit_fuzz_byte(record, 9) % 5u);
    event.flags = (uint8_t)(drafting_audit_fuzz_byte(record, 10) % 3u);
    if ((drafting_audit_fuzz_byte(record, 11) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 12) % 3u] = (uint8_t)drafting_audit_fuzz_byte(record, 13);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return POSTING_FOREIGN_CALENDAR_EVENT_SET;
}

static uint16_t drafting_audit_fuzz_fold_text(const uint8_t *record) {
    calendar_put_name event;
    uint32_t declared = drafting_audit_fuzz_length(record, 3, 56u);
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 4));
    tail_len = (drafting_audit_fuzz_byte(record, 5) & 1u) != 0u ? declared
              : drafting_audit_fuzz_byte(record, 6) % 65u;
    event.text_bytes = (uint16_t)declared;
    if ((drafting_audit_fuzz_byte(record, 7) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 8) % 6u] = (uint8_t)drafting_audit_fuzz_byte(record, 9);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (tail_len > DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX - sizeof event) {
        tail_len = DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX - sizeof event;
    }
    memset(drafting_audit_fuzz_payload + sizeof event, (int)(drafting_audit_fuzz_byte(record, 10) | 0x20u),
           tail_len);
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + tail_len;
    return (drafting_audit_fuzz_byte(record, 11) & 1u) != 0u ? POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED
                                                             : POSTING_FOREIGN_CALENDAR_EVENT_NAMED;
}

static uint16_t drafting_audit_fuzz_fold_removed(const uint8_t *record) {
    calendar_drop_event event;
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 3));
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return POSTING_FOREIGN_CALENDAR_EVENT_REMOVED;
}

static uint16_t drafting_audit_fuzz_fold_content(const uint8_t *record) {
    calendar_event_content_set event;
    uint32_t sum;
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 3));
    event.djs_bytes = (uint16_t)drafting_audit_fuzz_length(record, 4, CALENDAR_DJS_MAX);
    event.description_en_bytes = (uint16_t)drafting_audit_fuzz_length(record, 5, CALENDAR_DESCRIPTION_EN_MAX);
    event.description_bg_bytes = (uint16_t)drafting_audit_fuzz_length(record, 6, CALENDAR_DESCRIPTION_BG_MAX);
    event.short_description_en_bytes = (uint16_t)drafting_audit_fuzz_length(record, 7,
                                                                            CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    event.short_description_bg_bytes = (uint16_t)drafting_audit_fuzz_length(record, 8,
                                                                            CALENDAR_SHORT_DESCRIPTION_BG_MAX);
    event.dress_code_bytes = (uint16_t)drafting_audit_fuzz_length(record, 9, CALENDAR_DRESS_CODE_MAX);
    event.dress_code_bg_bytes = (uint16_t)drafting_audit_fuzz_length(record, 10, CALENDAR_DRESS_CODE_BG_MAX);
    event.cut_fields = (drafting_audit_fuzz_byte(record, 11) & 1u) != 0u
                       ? (uint16_t)(0x80u | (drafting_audit_fuzz_byte(record, 12) & 0x7Fu))
                       : (uint16_t)(drafting_audit_fuzz_byte(record, 12) & 0x7Fu);
    if ((drafting_audit_fuzz_byte(record, 13) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 14) % 8u] = (uint8_t)drafting_audit_fuzz_byte(record, 15);
    }
    sum = (uint32_t)event.djs_bytes + event.description_en_bytes + event.description_bg_bytes +
          event.short_description_en_bytes + event.short_description_bg_bytes +
          event.dress_code_bytes + event.dress_code_bg_bytes;
    tail_len = sum <= DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX - sizeof event ? sum : 0u;
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (tail_len > 0u) memset(drafting_audit_fuzz_payload + sizeof event, 'c', tail_len);
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + tail_len;
    return POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET;
}

static void drafting_audit_fuzz_ticket_row(const uint8_t *record, uint32_t index, calendar_ticket_row *row) {
    uint8_t flag = (uint8_t)drafting_audit_fuzz_byte(record, index);
    memset(row, 0, sizeof *row);
    row->price = (flag & 1u) != 0u ? -1 : (int64_t)drafting_audit_fuzz_byte(record, index + 1u) * 100;
    row->per_couple = (uint8_t)(drafting_audit_fuzz_byte(record, index + 2u) % 3u);
    row->en_len = (uint8_t)drafting_audit_fuzz_length(record, index + 3u, CALENDAR_TICKET_NAME_EN_MAX);
    row->bg_len = (uint8_t)drafting_audit_fuzz_length(record, index + 4u, CALENDAR_TICKET_NAME_BG_MAX);
    if ((flag & 2u) != 0u) row->reserved[drafting_audit_fuzz_byte(record, index + 5u) % 5u] = 1;
    memset(row->name_en, 't', sizeof row->name_en);
    memset(row->name_bg, 'b', sizeof row->name_bg);
}

static uint16_t drafting_audit_fuzz_fold_tickets(const uint8_t *record) {
    static const uint8_t counts[6] = {0u, 1u, 2u, 16u, 17u, 255u};
    calendar_event_tickets_set event;
    uint32_t count = counts[drafting_audit_fuzz_byte(record, 3) % 6u];
    uint32_t body = 0;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 4));
    event.count = (uint8_t)count;
    event.cut = (uint8_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    if ((drafting_audit_fuzz_byte(record, 6) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 7) % 6u] = (uint8_t)drafting_audit_fuzz_byte(record, 8);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (count <= 2u) {
        for (uint32_t index = 0; index < count; index++) {
            calendar_ticket_row row;
            drafting_audit_fuzz_ticket_row(record, 9u + index * 5u, &row);
            memcpy(drafting_audit_fuzz_payload + sizeof event + index * sizeof row, &row, sizeof row);
        }
        body = count * (uint32_t)CALENDAR_TICKET_ROW_BYTES;
    }
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + body;
    return POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET;
}

static void drafting_audit_fuzz_image_row(const uint8_t *record, uint32_t index, calendar_image_row *row) {
    static const uint8_t var_lengths[5] = {0u, 1u, 32u, 33u, 255u};
    static const uint16_t url_lengths[5] = {0u, 8u, 9u, 256u, 257u};
    uint8_t flag = (uint8_t)drafting_audit_fuzz_byte(record, index);
    memset(row, 0, sizeof *row);
    row->order = (uint16_t)drafting_audit_fuzz_word(record, index + 1u);
    row->var_len = var_lengths[drafting_audit_fuzz_byte(record, index + 2u) % 5u];
    row->url_len = url_lengths[drafting_audit_fuzz_byte(record, index + 3u) % 5u];
    if ((flag & 1u) != 0u) row->reserved = 1;
    if ((flag & 2u) != 0u) row->pad[drafting_audit_fuzz_byte(record, index + 4u) % 2u] = 1;
    memset(row->variant, (flag & 4u) != 0u ? 'A' : 'a', sizeof row->variant);
    memset(row->url, 'u', sizeof row->url);
    if ((flag & 8u) != 0u) memcpy(row->url, "https://", 8);
    else memcpy(row->url, "http://a", 8);
}

static uint16_t drafting_audit_fuzz_fold_images(const uint8_t *record) {
    static const uint8_t counts[6] = {0u, 1u, 2u, 16u, 17u, 255u};
    calendar_event_images_set event;
    uint32_t count = counts[drafting_audit_fuzz_byte(record, 3) % 6u];
    uint32_t body = 0;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 4));
    event.count = (uint8_t)count;
    event.cut = (uint8_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    if ((drafting_audit_fuzz_byte(record, 6) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 7) % 6u] = (uint8_t)drafting_audit_fuzz_byte(record, 8);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (count <= 2u) {
        for (uint32_t index = 0; index < count; index++) {
            calendar_image_row row;
            drafting_audit_fuzz_image_row(record, 9u + index * 5u, &row);
            memcpy(drafting_audit_fuzz_payload + sizeof event + index * sizeof row, &row, sizeof row);
        }
        body = count * (uint32_t)CALENDAR_IMAGE_ROW_BYTES;
    }
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + body;
    return POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
}

static uint16_t drafting_audit_fuzz_fold_route(const uint8_t *record) {
    static const uint16_t route_ids[4] = {0u, 1u, 64u, 65u};
    static const uint8_t channels[4] = {0u, 1u, 16u, 17u};
    static const uint8_t brands[4] = {0u, 1u, 8u, 9u};
    static const uint8_t masks[4] = {0u, 1u, 15u, 16u};
    editorial_route_set event;
    memset(&event, 0, sizeof event);
    event.route_id = route_ids[drafting_audit_fuzz_byte(record, 3) % 4u];
    event.channel = channels[drafting_audit_fuzz_byte(record, 4) % 4u];
    event.brand = brands[drafting_audit_fuzz_byte(record, 5) % 4u];
    event.kind_mask = masks[drafting_audit_fuzz_byte(record, 6) % 4u];
    event.enabled = (uint8_t)(drafting_audit_fuzz_byte(record, 7) % 3u);
    event.flags = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 9u);
    event.lang[0] = (drafting_audit_fuzz_byte(record, 9) & 1u) != 0u ? 'E' : 'e';
    event.lang[1] = (drafting_audit_fuzz_byte(record, 10) & 1u) != 0u ? '1' : 'n';
    if ((drafting_audit_fuzz_byte(record, 11) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 12) % 3u] = (uint8_t)drafting_audit_fuzz_byte(record, 13);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_ROUTE_SET;
}

static uint16_t drafting_audit_fuzz_fold_channel(const uint8_t *record) {
    static const uint8_t channels[4] = {0u, 1u, 16u, 17u};
    static const uint8_t modes[4] = {0u, 1u, 3u, 4u};
    static const uint8_t counts[4] = {0u, 1u, 4u, 5u};
    static const uint8_t name_bytes[4] = {0u, 1u, 32u, 33u};
    editorial_channel_set event;
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    event.channel = channels[drafting_audit_fuzz_byte(record, 3) % 4u];
    event.mode = modes[drafting_audit_fuzz_byte(record, 4) % 4u];
    event.enabled = (uint8_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    event.lang_count = counts[drafting_audit_fuzz_byte(record, 6) % 4u];
    event.name_bytes = name_bytes[drafting_audit_fuzz_byte(record, 7) % 4u];
    tail_len = event.name_bytes <= EDITORIAL_CHANNEL_NAME_MAX ? event.name_bytes : 0u;
    if ((drafting_audit_fuzz_byte(record, 8) & 1u) != 0u && tail_len > 0u) tail_len -= 1u;
    if ((drafting_audit_fuzz_byte(record, 9) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 10) % 3u] = (uint8_t)drafting_audit_fuzz_byte(record, 11);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (tail_len > 0u) memset(drafting_audit_fuzz_payload + sizeof event, 'n', tail_len);
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + tail_len;
    return EDITORIAL_CHANNEL_SET;
}

static uint16_t drafting_audit_fuzz_fold_window(const uint8_t *record) {
    static const uint16_t days[6] = {0u, 1u, 30u, 365u, 366u, 65535u};
    editorial_planning_window_set event;
    memset(&event, 0, sizeof event);
    event.days_before = days[drafting_audit_fuzz_byte(record, 3) % 6u];
    if ((drafting_audit_fuzz_byte(record, 4) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 5) % 6u] = (uint8_t)drafting_audit_fuzz_byte(record, 6);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_PLANNING_WINDOW_SET;
}

static uint16_t drafting_audit_fuzz_fold_post_drafted(const uint8_t *record) {
    static const uint32_t revisions[4] = {0u, 1u, UINT32_MAX, 2u};
    static const uint16_t text_lengths[4] = {0u, 4u, 8192u, 8193u};
    editorial_post_drafted event;
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 3));
    drafting_audit_fuzz_id(event.event_id, drafting_audit_fuzz_word(record, 4));
    event.revision = revisions[drafting_audit_fuzz_byte(record, 5) % 4u];
    event.channel = (uint8_t)((drafting_audit_fuzz_byte(record, 6) % 18u));
    event.brand = (uint8_t)((drafting_audit_fuzz_byte(record, 7) % 10u));
    event.kind = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 5u);
    event.text_bytes = text_lengths[drafting_audit_fuzz_byte(record, 9) % 4u];
    event.lang[0] = (drafting_audit_fuzz_byte(record, 10) & 1u) != 0u ? 'E' : 'e';
    event.lang[1] = (drafting_audit_fuzz_byte(record, 11) & 1u) != 0u ? '1' : 'n';
    event.image_count = (uint8_t)(drafting_audit_fuzz_byte(record, 12) % 6u);
    event.origin = (uint8_t)(drafting_audit_fuzz_byte(record, 13) % 3u);
    if ((drafting_audit_fuzz_byte(record, 14) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 15) % 7u] = (uint8_t)drafting_audit_fuzz_byte(record, 16);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    tail_len = event.text_bytes <= 4u ? event.text_bytes : 0u;
    if (tail_len > 0u) memset(drafting_audit_fuzz_payload + sizeof event, 'p', tail_len);
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + tail_len;
    return EDITORIAL_POST_DRAFTED;
}

static uint16_t drafting_audit_fuzz_fold_post_stale(const uint8_t *record) {
    editorial_post_stale event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
    event.revision = (uint32_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    event.reason = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 7u);
    event.reserved[0] = (uint8_t)drafting_audit_fuzz_byte(record, 7);
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_POST_STALE;
}

static uint16_t drafting_audit_fuzz_fold_post_approved(const uint8_t *record) {
    editorial_post_approved event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
    event.revision = (uint32_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    event.person = (uint32_t)drafting_audit_fuzz_byte(record, 6) % 3u;
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_POST_APPROVED;
}

static uint16_t drafting_audit_fuzz_fold_post_scheduled(const uint8_t *record) {
    editorial_post_scheduled event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
    event.revision = (uint32_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
    event.channel = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 18u);
    event.reserved[0] = (uint8_t)drafting_audit_fuzz_byte(record, 7);
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_POST_SCHEDULED;
}

static uint16_t drafting_audit_fuzz_fold_post_state_a(const uint8_t *record) {
    uint32_t selector = drafting_audit_fuzz_byte(record, 3) % 3u;
    if (selector == 0u) return drafting_audit_fuzz_fold_post_stale(record);
    if (selector == 1u) return drafting_audit_fuzz_fold_post_approved(record);
    return drafting_audit_fuzz_fold_post_scheduled(record);
}

static uint16_t drafting_audit_fuzz_fold_post_state_b(const uint8_t *record) {
    if ((drafting_audit_fuzz_byte(record, 3) & 1u) == 0u) {
        editorial_post_rejected event;
        memset(&event, 0, sizeof event);
        drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
        event.revision = (uint32_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
        event.person = (uint32_t)drafting_audit_fuzz_byte(record, 6) % 3u;
        event.note_bytes = (uint16_t)(drafting_audit_fuzz_byte(record, 7) * 3u);
        event.reason = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 6u);
        event.actor = (uint8_t)(drafting_audit_fuzz_byte(record, 9) % 4u);
        memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
        drafting_audit_fuzz_valid_len = sizeof event;
        return EDITORIAL_POST_REJECTED;
    }
    {
        editorial_post_withdrawn event;
        memset(&event, 0, sizeof event);
        drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
        event.revision = (uint32_t)(drafting_audit_fuzz_byte(record, 5) % 3u);
        event.person = (uint32_t)drafting_audit_fuzz_byte(record, 6) % 3u;
        event.note_bytes = (uint16_t)(drafting_audit_fuzz_byte(record, 7) * 3u);
        event.reason = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 6u);
        event.actor = (uint8_t)(drafting_audit_fuzz_byte(record, 9) % 4u);
        memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
        drafting_audit_fuzz_valid_len = sizeof event;
        return EDITORIAL_POST_WITHDRAWN;
    }
}

static uint16_t drafting_audit_fuzz_fold_pub_due(const uint8_t *record) {
    static const uint32_t revisions[4] = {0u, 1u, UINT32_MAX, 2u};
    editorial_pub_due event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.pub_id, drafting_audit_fuzz_word(record, 3));
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
    event.revision = revisions[drafting_audit_fuzz_byte(record, 5) % 4u];
    event.channel = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 18u);
    event.attempt = (uint16_t)(drafting_audit_fuzz_byte(record, 7) == 0u ? 101u
                               : drafting_audit_fuzz_byte(record, 7) % 101u);
    event.mode = (uint8_t)(drafting_audit_fuzz_byte(record, 8) % 5u);
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_PUB_DUE;
}

static uint16_t drafting_audit_fuzz_fold_pub_live(const uint8_t *record) {
    static const uint16_t remote_lengths[4] = {0u, 1u, 128u, 129u};
    static const uint16_t url_lengths[3] = {0u, 512u, 513u};
    editorial_pub_live event;
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.pub_id, drafting_audit_fuzz_word(record, 3));
    event.channel = (uint8_t)(drafting_audit_fuzz_byte(record, 4) % 18u);
    event.actor = (uint8_t)(drafting_audit_fuzz_byte(record, 5) % 4u);
    event.confirmed = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 2u);
    event.remote_id_bytes = remote_lengths[drafting_audit_fuzz_byte(record, 7) % 4u];
    event.url_bytes = url_lengths[drafting_audit_fuzz_byte(record, 8) % 3u];
    if ((drafting_audit_fuzz_byte(record, 9) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 10) % 5u] = (uint8_t)drafting_audit_fuzz_byte(record, 11);
    }
    tail_len = (uint32_t)event.remote_id_bytes + event.url_bytes;
    if (tail_len > DRAFTING_AUDIT_FUZZ_PAYLOAD_MAX - sizeof event) tail_len = 0u;
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    if (tail_len > 0u) memset(drafting_audit_fuzz_payload + sizeof event, 'r', tail_len);
    drafting_audit_fuzz_valid_len = (uint32_t)sizeof event + tail_len;
    return EDITORIAL_PUB_LIVE;
}

static uint16_t drafting_audit_fuzz_fold_pub_attention(const uint8_t *record) {
    static const uint32_t revisions[4] = {0u, 1u, UINT32_MAX, 2u};
    editorial_pub_attention event;
    memset(&event, 0, sizeof event);
    drafting_audit_fuzz_id(event.pub_id, drafting_audit_fuzz_word(record, 3));
    drafting_audit_fuzz_id(event.post_id, drafting_audit_fuzz_word(record, 4));
    event.revision = revisions[drafting_audit_fuzz_byte(record, 5) % 4u];
    event.channel = (uint8_t)(drafting_audit_fuzz_byte(record, 6) % 18u);
    event.reason = (uint8_t)(drafting_audit_fuzz_byte(record, 7) % 6u);
    if ((drafting_audit_fuzz_byte(record, 8) & 1u) != 0u) {
        event.reserved[drafting_audit_fuzz_byte(record, 9) % 2u] = (uint8_t)drafting_audit_fuzz_byte(record, 10);
    }
    memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
    drafting_audit_fuzz_valid_len = sizeof event;
    return EDITORIAL_PUB_ATTENTION_NEEDED;
}

static uint16_t drafting_audit_fuzz_fold_clock(const uint8_t *record) {
    if ((drafting_audit_fuzz_byte(record, 3) & 1u) != 0u) {
        clock_wake event;
        memset(&event, 0, sizeof event);
        event.after_s = (uint32_t)(drafting_audit_fuzz_byte(record, 4) % 5u);
        event.from_s = (uint32_t)drafting_audit_fuzz_byte(record, 5);
        memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
        drafting_audit_fuzz_valid_len = sizeof event;
        return EDITORIAL_CLOCK_WAKE;
    }
    {
        clock_tick event;
        memset(&event, 0, sizeof event);
        event.at_s = (uint32_t)drafting_audit_fuzz_word(record, 4);
        memcpy(drafting_audit_fuzz_payload, &event, sizeof event);
        drafting_audit_fuzz_valid_len = sizeof event;
        return EDITORIAL_CLOCK_TICK;
    }
}

static uint16_t drafting_audit_fuzz_fold_post_selector(const uint8_t *record) {
    uint32_t selector = drafting_audit_fuzz_byte(record, 1);
    if ((selector & 1u) != 0u) return drafting_audit_fuzz_fold_post_drafted(record);
    if ((selector & 2u) != 0u) return drafting_audit_fuzz_fold_post_state_a(record);
    return drafting_audit_fuzz_fold_post_state_b(record);
}

static uint16_t drafting_audit_fuzz_fold_pub_selector(const uint8_t *record) {
    uint32_t selector = drafting_audit_fuzz_byte(record, 1) % 3u;
    if (selector == 0u) return drafting_audit_fuzz_fold_pub_due(record);
    if (selector == 1u) return drafting_audit_fuzz_fold_pub_live(record);
    return drafting_audit_fuzz_fold_pub_attention(record);
}

static uint16_t drafting_audit_fuzz_build_fold_a(const uint8_t *record) {
    switch (drafting_audit_fuzz_byte(record, 0) % 6u) {
        case 0: return drafting_audit_fuzz_fold_set(record);
        case 1: return drafting_audit_fuzz_fold_text(record);
        case 2: return drafting_audit_fuzz_fold_removed(record);
        case 3: return drafting_audit_fuzz_fold_content(record);
        case 4: return drafting_audit_fuzz_fold_tickets(record);
        default: return drafting_audit_fuzz_fold_images(record);
    }
}

static uint16_t drafting_audit_fuzz_build_fold_b(const uint8_t *record) {
    switch (drafting_audit_fuzz_byte(record, 0) % 6u) {
        case 0: return drafting_audit_fuzz_fold_route(record);
        case 1: return drafting_audit_fuzz_fold_channel(record);
        case 2: return drafting_audit_fuzz_fold_window(record);
        case 3: return drafting_audit_fuzz_fold_post_selector(record);
        case 4: return drafting_audit_fuzz_fold_pub_selector(record);
        default: return drafting_audit_fuzz_fold_clock(record);
    }
}

static uint16_t drafting_audit_fuzz_build_fold(const uint8_t *record) {
    uint32_t selector = drafting_audit_fuzz_byte(record, 0) % 12u;
    if (selector < 6u) return drafting_audit_fuzz_build_fold_a(record);
    return drafting_audit_fuzz_build_fold_b(record);
}

void drafting_audit_fuzz_fold_case(const uint8_t *record, drafting_state *state, evtest *bench) {
    ev_head head;
    uint16_t kind;
    if ((record[0] & 0x3Fu) == 0x3Fu) {
        drafting_audit_fuzz_capacity_case(record, state, bench);
        return;
    }
    memset(drafting_audit_fuzz_payload, 0, sizeof drafting_audit_fuzz_payload);
    drafting_audit_fuzz_valid_len = 0u;
    kind = drafting_audit_fuzz_build_fold(record);
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = drafting_audit_fuzz_head_len(record, drafting_audit_fuzz_valid_len);
    head.seq = drafting_audit_fuzz_word(record, 20);
    head.time_us = (int64_t)drafting_audit_fuzz_byte(record, 21) * 1000000;
    (void)drafting_fold(state, &head, drafting_audit_fuzz_payload);
}
