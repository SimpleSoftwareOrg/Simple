#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

enum { WHERE_BYTES = 64 };

typedef struct where_range {
    uint32_t first;
    uint32_t last;
} where_range;

static const char *const WHERE_SERVICES[] = {[POSTING_PICTURE_FORM_TELEGRAM] = "Telegram", [POSTING_PICTURE_FORM_SERVICE] = "Viber",
                                             [POSTING_PICTURE_FORM_GOOGLE] = "Google", [POSTING_PICTURE_FORM_FACEBOOK] = "Facebook",
                                             [POSTING_PICTURE_FORM_INSTAGRAM] = "Instagram"};

static const char *const WHERE_WORDS[] = {[POSTING_PICTURE_FORM_TELEGRAM] = "telegram", [POSTING_PICTURE_FORM_SERVICE] = "viber",
                                          [POSTING_PICTURE_FORM_GOOGLE] = "google", [POSTING_PICTURE_FORM_FACEBOOK] = "facebook",
                                          [POSTING_PICTURE_FORM_INSTAGRAM] = "instagram"};

static const where_range WHERE_LETTERS[] = {{0x09, 0x0A}, {0x0D, 0x0D}, {0x20, 0x7E}, {0xA0, 0x17F}, {0x370, 0x4FF}, {0x2010, 0x2027},
                                            {0x2030, 0x203A}, {0x20AC, 0x20AC}, {0x20B4, 0x20B4}, {0x20BD, 0x20BD},
                                            {0x2116, 0x2116}, {0x2122, 0x2122}, {0x2212, 0x2212}};

static uint32_t service_of(const posting_sheets_source *source) {
    const posting_content_channel *channel;
    if (source->content == NULL || source->channel < 1u || source->channel > POSTING_CONTENT_CHANNELS_CAP) return 0u;
    channel = &source->content->channels[source->channel - 1u];
    if (channel->has_desc == 0u || channel->desc.service >= sizeof WHERE_SERVICES / sizeof WHERE_SERVICES[0]) return 0u;
    return channel->desc.service;
}

void posting_sheets_put_service(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const uint32_t service = service_of(source);
    if (service == 0u) return;
    rows_text(builder, POSTING_ROW_KEY_SERVICE, core_str_from_cstr(WHERE_WORDS[service]));
    rows_unsigned(builder, POSTING_ROW_KEY_SERVICE_IN_NAME, core_str_starts_with(item->channel, core_str_from_cstr(WHERE_SERVICES[service])) ? 1u : 0u);
}

void posting_sheets_put_where(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const uint32_t number = service_of(source);
    const char *service = number == 0u ? NULL : WHERE_SERVICES[number];
    char room[WHERE_BYTES];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    if (item->has_item_id == 0u || item->channel.len == 0u) return;
    if (service != NULL && !core_str_starts_with(item->channel, core_str_from_cstr(service))) {
        posting_view_buf_cstr(&buf, service);
        posting_view_buf_cstr(&buf, ", ");
    }
    posting_view_buf_plain(&buf, item->channel.ptr, item->channel.len);
    rows_text(builder, POSTING_SHEETS_KEY_WHERE, (core_str_t){room, buf.used});
}

static uint32_t point_at(core_str_t text, size_t pos, size_t bytes) {
    static const unsigned char lead_bits[] = {0x7F, 0x7F, 0x1F, 0x0F, 0x07};
    uint32_t point = (unsigned char)text.ptr[pos] & lead_bits[bytes];
    for (size_t next = 1u; next < bytes; next++) point = point << 6u | ((unsigned char)text.ptr[pos + next] & 0x3Fu);
    return point;
}

static bool is_letter_of_the_page(uint32_t point) {
    for (size_t index = 0u; index < sizeof WHERE_LETTERS / sizeof WHERE_LETTERS[0]; index++) {
        if (point >= WHERE_LETTERS[index].first && point <= WHERE_LETTERS[index].last) return true;
    }
    return false;
}

static bool is_drawn_whole(core_str_t text) {
    size_t pos = 0u;
    while (pos < text.len) {
        unsigned char sign[4] = {0};
        const size_t left = text.len - pos < sizeof sign ? text.len - pos : sizeof sign;
        size_t bytes;
        memcpy(sign, text.ptr + pos, left);
        bytes = json_utf8_seq_len(sign, left);
        if (bytes == 0u || !is_letter_of_the_page(point_at(text, pos, bytes))) return false;
        pos += bytes;
    }
    return true;
}

void posting_sheets_put_signs(rows *builder, core_str_t text) {
    if (text.ptr == NULL || is_drawn_whole(text)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_UNREAD);
    rows_text(builder, POSTING_SHEETS_UNREAD_KEY_ID, core_str_from_cstr("signs"));
    rows_text(builder, POSTING_SHEETS_UNREAD_KEY_TEXT,
              core_str_from_cstr("A sign that this device cannot draw is an empty box or nothing here. The post itself is not changed."));
}

bool posting_sheets_has_strange_signs(core_str_t text) {
    return text.ptr != NULL && !is_drawn_whole(text);
}
