#include "lib/fmt/post/tests/post_fixture.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

static const char fx_lower[] = "abcdefghijklmnopqrstuvwxyz";
static const char fx_upper[] = "ABCDEFGHIJKLMNOPQRST";
static const char fx_cyr[16][2] = {
    "\xd0\xb0", "\xd0\xb1", "\xd0\xb2", "\xd0\xb3", "\xd0\xb4", "\xd0\xb5", "\xd0\xb6", "\xd0\xb7",
    "\xd0\xb8", "\xd0\xb9", "\xd0\xba", "\xd0\xbb", "\xd0\xbc", "\xd0\xbd", "\xd0\xbe", "\xd0\xbf"
};

static char fx_name[POST_NAME_MAX];
static char fx_djs[POST_DJS_BYTES_MAX];
static char fx_desc_en[POST_DESC_EN_MAX];
static char fx_desc_bg[POST_DESC_BG_MAX];
static char fx_short_en[POST_SHORT_EN_MAX];
static char fx_short_bg[POST_SHORT_BG_MAX];
static char fx_dress_en[POST_DRESS_EN_MAX];
static char fx_dress_bg[POST_DRESS_BG_MAX];

static uint8_t fx_cstr_u8_len(const char *text, uint8_t max_len) {
    uint8_t len = 0u;
    if (text == NULL) {
        return 0u;
    }
    while (len < max_len && text[len] != '\0') {
        len += 1u;
    }
    return len;
}

static uint16_t fx_cstr_u16_len(const char *text, uint16_t max_len) {
    uint16_t len = 0u;
    if (text == NULL) {
        return 0u;
    }
    while (len < max_len && text[len] != '\0') {
        len += 1u;
    }
    return len;
}

static void fx_fill_ascii(char *out, size_t len) {
    size_t index;
    for (index = 0; index < len; index++) {
        if (index > 0 && index % 64u == 63u) {
            out[index] = ' ';
        } else {
            out[index] = fx_lower[index % 26u];
        }
    }
}

static void fx_fill_cyrillic(char *out, size_t len) {
    size_t index;
    for (index = 0; index + 1u < len; index += 2u) {
        size_t letter = (index / 2u) % 16u;
        out[index] = fx_cyr[letter][0];
        out[index + 1u] = fx_cyr[letter][1];
    }
}

static void fx_fill_djs(char *out) {
    size_t offset = 0;
    size_t index;
    for (index = 0; index < POST_DJS_MAX; index++) {
        size_t item_len = index == 15u ? 64u : 63u;
        memset(out + offset, (unsigned char)fx_upper[index % 20u], item_len);
        offset += item_len;
        if (index + 1u < POST_DJS_MAX) {
            out[offset] = '\n';
            offset += 1u;
        }
    }
}

void post_fx_set_ticket(post_ticket_row *row, post_fx_price spec, const char *name_en,
                        const char *name_bg) {
    uint8_t len_en = fx_cstr_u8_len(name_en, POST_TICKET_NAME_EN_MAX);
    uint8_t len_bg = fx_cstr_u8_len(name_bg, POST_TICKET_NAME_BG_MAX);
    memset(row, 0, sizeof *row);
    row->price = spec.price;
    row->per_couple = spec.couple;
    row->name_en_len = len_en;
    row->name_bg_len = len_bg;
    if (len_en > 0u) {
        memcpy(row->name_en, name_en, len_en);
    }
    if (len_bg > 0u) {
        memcpy(row->name_bg, name_bg, len_bg);
    }
}

void post_fx_set_image(post_image_row *row, uint16_t order, const char *variant, const char *url) {
    uint8_t var_len = fx_cstr_u8_len(variant, POST_VARIANT_MAX);
    uint16_t url_len = fx_cstr_u16_len(url, POST_URL_MAX);
    memset(row, 0, sizeof *row);
    row->order = order;
    row->variant_len = var_len;
    row->url_len = url_len;
    if (var_len > 0u) {
        memcpy(row->variant, variant, var_len);
    }
    if (url_len > 0u) {
        memcpy(row->url, url, url_len);
    }
}

static void fx_fill_sample_media(post_event *event, post_ticket_row tickets[POST_TICKETS_MAX],
                                 post_image_row images[POST_IMAGES_MAX]) {
    post_fx_set_ticket(&tickets[0], (post_fx_price){1500, 0u}, "Early bird", "Ранен билет");
    post_fx_set_ticket(&tickets[1], (post_fx_price){2500, 1u}, "Couple pass", "Двоен билет");
    post_fx_set_ticket(&tickets[2], (post_fx_price){0, 0u}, "Guest list", "Списък");
    event->tickets = tickets;
    event->ticket_count = 3u;
    post_fx_set_image(&images[0], 30u, "square", "https://media.club.example/events/demo/square-30.jpg");
    post_fx_set_image(&images[1], 20u, "portrait", "https://media.club.example/events/demo/portrait-20.jpg");
    post_fx_set_image(&images[2], 10u, "portrait", "https://media.club.example/events/demo/portrait-10.jpg");
    post_fx_set_image(&images[3], 5u, "landscape-text", "https://media.club.example/events/demo/land-5.jpg");
    event->images = images;
    event->image_count = 4u;
}

void post_fx_sample(post_event *event, post_ticket_row tickets[POST_TICKETS_MAX],
                    post_image_row images[POST_IMAGES_MAX]) {
    memset(event, 0, sizeof *event);
    event->name = core_str_from_cstr("Night Session");
    event->start_local = (post_local_date){2026u, 5u, 15u, 23u, 0u, 4u, 0u};
    event->djs = core_str_from_cstr("DJ Nova\nDJ Kestrel");
    event->description_en = core_str_from_cstr("Full English description for the sample event.");
    event->description_bg = core_str_from_cstr("Пълно българско описание за примерното събитие.");
    event->short_description_en = core_str_from_cstr("Late-night showcase with resident selectors.");
    event->short_description_bg = core_str_from_cstr("Късна вечер с резидент артисти.");
    event->dress_code = core_str_from_cstr("Smart casual");
    event->dress_code_bg = core_str_from_cstr("Елегантно облекло");
    fx_fill_sample_media(event, tickets, images);
}

static void fx_fill_long_tickets(post_ticket_row tickets[POST_TICKETS_MAX]) {
    size_t index;
    for (index = 0; index < POST_TICKETS_MAX; index++) {
        memset(&tickets[index], 0, sizeof tickets[index]);
        tickets[index].price = (int64_t)((index + 1u) * 1000u);
        tickets[index].per_couple = (index % 2u) != 0u ? 1u : 0u;
        tickets[index].name_en_len = POST_TICKET_NAME_EN_MAX;
        tickets[index].name_bg_len = POST_TICKET_NAME_BG_MAX;
        fx_fill_ascii(tickets[index].name_en, POST_TICKET_NAME_EN_MAX);
        fx_fill_cyrillic(tickets[index].name_bg, POST_TICKET_NAME_BG_MAX);
    }
}

static void fx_fill_long_images(post_image_row images[POST_IMAGES_MAX]) {
    static const char prefix[] = "https://media.club.example/events/";
    size_t prefix_len = sizeof prefix - 1u;
    uint16_t order = POST_IMAGES_MAX;
    size_t index;
    for (index = 0; index < POST_IMAGES_MAX; index++) {
        memset(&images[index], 0, sizeof images[index]);
        images[index].order = order;
        order -= 1u;
        images[index].variant_len = POST_VARIANT_MAX;
        images[index].url_len = POST_URL_MAX;
        memset(images[index].variant, 'v', POST_VARIANT_MAX);
        images[index].variant[0] = fx_lower[index % 10u];
        memcpy(images[index].url, prefix, prefix_len);
        memset(images[index].url + prefix_len, 'x', POST_URL_MAX - prefix_len);
    }
}

static void fx_fill_longest_texts(post_event *event) {
    fx_fill_ascii(fx_name, sizeof fx_name);
    fx_fill_djs(fx_djs);
    fx_fill_ascii(fx_desc_en, sizeof fx_desc_en);
    fx_fill_cyrillic(fx_desc_bg, sizeof fx_desc_bg);
    fx_fill_ascii(fx_short_en, sizeof fx_short_en);
    fx_fill_cyrillic(fx_short_bg, sizeof fx_short_bg);
    fx_fill_ascii(fx_dress_en, sizeof fx_dress_en);
    fx_fill_cyrillic(fx_dress_bg, sizeof fx_dress_bg);
    event->name = (core_str_t){fx_name, sizeof fx_name};
    event->djs = (core_str_t){fx_djs, sizeof fx_djs};
    event->description_en = (core_str_t){fx_desc_en, sizeof fx_desc_en};
    event->description_bg = (core_str_t){fx_desc_bg, sizeof fx_desc_bg};
    event->short_description_en = (core_str_t){fx_short_en, sizeof fx_short_en};
    event->short_description_bg = (core_str_t){fx_short_bg, sizeof fx_short_bg};
    event->dress_code = (core_str_t){fx_dress_en, sizeof fx_dress_en};
    event->dress_code_bg = (core_str_t){fx_dress_bg, sizeof fx_dress_bg};
}

void post_fx_longest(post_event *event, post_ticket_row tickets[POST_TICKETS_MAX],
                     post_image_row images[POST_IMAGES_MAX]) {
    memset(event, 0, sizeof *event);
    event->start_local = (post_local_date){2026u, 12u, 31u, 23u, 59u, 3u, 0u};
    fx_fill_longest_texts(event);
    fx_fill_long_tickets(tickets);
    fx_fill_long_images(images);
    event->tickets = tickets;
    event->ticket_count = POST_TICKETS_MAX;
    event->images = images;
    event->image_count = POST_IMAGES_MAX;
}

post_limits post_fx_limits(uint8_t language, uint32_t text_max_bytes, uint8_t show_prices) {
    post_limits limits;
    memset(&limits, 0, sizeof limits);
    limits.language = language;
    limits.text_max_bytes = text_max_bytes;
    limits.show_prices = show_prices;
    return limits;
}

bool post_fx_valid_utf8(const char *bytes, size_t len) {
    unsigned char chunk[4];
    size_t offset = 0;
    while (offset < len) {
        size_t avail = len - offset;
        size_t take = avail > 4u ? 4u : avail;
        size_t step;
        memcpy(chunk, bytes + offset, take);
        step = json_utf8_seq_len(chunk, take);
        if (step == 0 || step > avail) {
            return false;
        }
        offset += step;
    }
    return true;
}
