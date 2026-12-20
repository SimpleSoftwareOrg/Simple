#include "lib/fmt/post/src/post_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum {
    POST_MONTHS_COUNT = 12,
    POST_MONTH_FEB = 2,
    POST_LEAP_FEB_DAYS = 29,
    POST_WEEKDAY_MAX = 6,
    POST_HOUR_MAX = 23,
    POST_MINUTE_MAX = 59,
    POST_HTTPS_PREFIX_LEN = 8,
    POST_URL_ASCII_MIN = 0x21,
    POST_URL_ASCII_MAX = 0x7E,
    POST_UTF8_CHUNK = 4
};

static const uint8_t post_month_lengths[POST_MONTHS_COUNT] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

bool post_valid_utf8(const char *bytes, size_t len) {
    unsigned char chunk[POST_UTF8_CHUNK];
    size_t offset = 0;
    while (offset < len) {
        size_t avail = len - offset;
        size_t take = avail > POST_UTF8_CHUNK ? POST_UTF8_CHUNK : avail;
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

size_t post_utf8_prefix(const char *bytes, size_t len, size_t max_bytes) {
    unsigned char chunk[POST_UTF8_CHUNK];
    size_t offset = 0;
    size_t limit = len < max_bytes ? len : max_bytes;
    while (offset < limit) {
        size_t avail = limit - offset;
        size_t take = avail > POST_UTF8_CHUNK ? POST_UTF8_CHUNK : avail;
        size_t step;
        memcpy(chunk, bytes + offset, take);
        step = json_utf8_seq_len(chunk, take);
        if (step == 0 || step > avail) {
            break;
        }
        offset += step;
    }
    return offset;
}

static bool post_is_leap_year(uint16_t year) {
    if (year % 400u == 0u) {
        return true;
    }
    return year % 4u == 0u && year % 100u != 0u;
}

static uint8_t post_days_in_month(uint16_t year, uint8_t month) {
    if (month == POST_MONTH_FEB && post_is_leap_year(year)) {
        return POST_LEAP_FEB_DAYS;
    }
    return post_month_lengths[month - 1u];
}

static post_status post_validate_date(const post_local_date *date) {
    bool bad_year = date->year < POST_YEAR_MIN || date->year > POST_YEAR_MAX;
    bool bad_month = date->month < 1u || date->month > POST_MONTHS_COUNT;
    bool bad_clock = date->hour > POST_HOUR_MAX || date->minute > POST_MINUTE_MAX;
    if (bad_year || bad_month || bad_clock || date->weekday > POST_WEEKDAY_MAX) {
        return POST_ERR_DATE;
    }
    if (date->day < 1u || date->day > post_days_in_month(date->year, date->month)) {
        return POST_ERR_DATE;
    }
    return POST_OK;
}

static post_status post_validate_text(core_str_t text, size_t max_bytes) {
    if (text.ptr == NULL && text.len > 0) {
        return POST_ERR_ARG;
    }
    if (text.len > max_bytes) {
        return POST_ERR_BOUND;
    }
    if (text.len > 0 && !post_valid_utf8(text.ptr, text.len)) {
        return POST_ERR_UTF8;
    }
    return POST_OK;
}

static post_status post_validate_djs_line(size_t line_len, size_t *count) {
    if (line_len == 0) {
        return POST_OK;
    }
    *count += 1u;
    if (line_len > POST_DJ_BYTES_MAX || *count > POST_DJS_MAX) {
        return POST_ERR_BOUND;
    }
    return POST_OK;
}

static post_status post_validate_djs(core_str_t djs) {
    post_status status = post_validate_text(djs, POST_DJS_BYTES_MAX);
    size_t offset = 0;
    size_t line_len = 0;
    size_t count = 0;
    while (status == POST_OK && offset <= djs.len) {
        if (offset == djs.len || djs.ptr[offset] == '\n') {
            status = post_validate_djs_line(line_len, &count);
            line_len = 0;
        } else {
            line_len += 1u;
        }
        offset += 1u;
    }
    return status;
}

static bool post_is_variant_byte(unsigned char byte) {
    bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
    bool digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
    return lower || digit || byte == (unsigned char)'-';
}

post_status post_validate_variant_slice(core_str_t slice) {
    size_t index;
    if (slice.ptr == NULL && slice.len > 0) {
        return POST_ERR_ARG;
    }
    if (slice.len > POST_VARIANT_MAX) {
        return POST_ERR_BOUND;
    }
    if (slice.len == 0) {
        return POST_ERR_IMAGE;
    }
    for (index = 0; index < slice.len; index++) {
        if (!post_is_variant_byte((unsigned char)slice.ptr[index])) {
            return POST_ERR_IMAGE;
        }
    }
    return POST_OK;
}

static post_status post_validate_url(const char *url, size_t len) {
    size_t index;
    if (len > POST_URL_MAX) {
        return POST_ERR_BOUND;
    }
    if (len <= POST_HTTPS_PREFIX_LEN || memcmp(url, "https://", POST_HTTPS_PREFIX_LEN) != 0) {
        return POST_ERR_IMAGE;
    }
    for (index = 0; index < len; index++) {
        unsigned char byte = (unsigned char)url[index];
        if (byte < POST_URL_ASCII_MIN || byte > POST_URL_ASCII_MAX) {
            return POST_ERR_IMAGE;
        }
    }
    return POST_OK;
}

static post_status post_validate_ticket_row(const post_ticket_row *row) {
    if (row->price < 0 || row->per_couple > 1u) {
        return POST_ERR_BOUND;
    }
    if (row->name_en_len > POST_TICKET_NAME_EN_MAX || row->name_bg_len > POST_TICKET_NAME_BG_MAX) {
        return POST_ERR_BOUND;
    }
    if (!post_valid_utf8(row->name_en, row->name_en_len)) {
        return POST_ERR_UTF8;
    }
    if (!post_valid_utf8(row->name_bg, row->name_bg_len)) {
        return POST_ERR_UTF8;
    }
    return POST_OK;
}

static post_status post_validate_tickets(const post_event *event) {
    size_t index;
    if (event->ticket_count > POST_TICKETS_MAX) {
        return POST_ERR_BOUND;
    }
    if (event->ticket_count > 0 && event->tickets == NULL) {
        return POST_ERR_ARG;
    }
    for (index = 0; index < event->ticket_count; index++) {
        post_status status = post_validate_ticket_row(&event->tickets[index]);
        if (status != POST_OK) {
            return status;
        }
    }
    return POST_OK;
}

static post_status post_validate_image_row(const post_image_row *row) {
    core_str_t variant = {row->variant, row->variant_len};
    post_status status = post_validate_variant_slice(variant);
    if (status != POST_OK) {
        return status;
    }
    return post_validate_url(row->url, row->url_len);
}

static post_status post_validate_images(const post_event *event) {
    size_t index;
    if (event->image_count > POST_IMAGES_MAX) {
        return POST_ERR_BOUND;
    }
    if (event->image_count > 0 && event->images == NULL) {
        return POST_ERR_ARG;
    }
    for (index = 0; index < event->image_count; index++) {
        post_status status = post_validate_image_row(&event->images[index]);
        if (status != POST_OK) {
            return status;
        }
    }
    return POST_OK;
}

static post_status post_validate_event_texts(const post_event *event) {
    post_status status = post_validate_text(event->name, POST_NAME_MAX);
    status = status == POST_OK ? post_validate_djs(event->djs) : status;
    status = status == POST_OK ? post_validate_text(event->description_en, POST_DESC_EN_MAX) : status;
    status = status == POST_OK ? post_validate_text(event->description_bg, POST_DESC_BG_MAX) : status;
    status = status == POST_OK ? post_validate_text(event->short_description_en, POST_SHORT_EN_MAX) : status;
    status = status == POST_OK ? post_validate_text(event->short_description_bg, POST_SHORT_BG_MAX) : status;
    status = status == POST_OK ? post_validate_text(event->dress_code, POST_DRESS_EN_MAX) : status;
    status = status == POST_OK ? post_validate_text(event->dress_code_bg, POST_DRESS_BG_MAX) : status;
    return status;
}

post_status post_validate_event(const post_event *event) {
    post_status status;
    if (event == NULL) {
        return POST_ERR_ARG;
    }
    if (event->cut_mask > POST_CUT_KNOWN_MASK) {
        return POST_ERR_BOUND;
    }
    status = post_validate_date(&event->start_local);
    status = status == POST_OK ? post_validate_event_texts(event) : status;
    status = status == POST_OK ? post_validate_tickets(event) : status;
    status = status == POST_OK ? post_validate_images(event) : status;
    return status;
}

static post_status post_validate_common_limits(const post_limits *limits) {
    if (limits == NULL) {
        return POST_ERR_ARG;
    }
    if (limits->language != POST_LANG_EN && limits->language != POST_LANG_BG) {
        return POST_ERR_ARG;
    }
    if (limits->show_prices > 1u) {
        return POST_ERR_ARG;
    }
    return POST_OK;
}

post_status post_validate_text_limits(const post_limits *limits, size_t cap, size_t *effective_limit) {
    post_status status = post_validate_common_limits(limits);
    size_t limit;
    if (status != POST_OK) {
        return status;
    }
    limit = limits->text_max_bytes;
    if (limit == 0 || limit > POST_TEXT_OUTPUT_MAX) {
        limit = POST_TEXT_OUTPUT_MAX;
    }
    if (cap < limit) {
        return POST_ERR_SPACE;
    }
    *effective_limit = limit;
    return POST_OK;
}

post_status post_validate_title_limits(const post_limits *limits, size_t cap, size_t *effective_limit) {
    post_status status = post_validate_common_limits(limits);
    size_t limit;
    if (status != POST_OK) {
        return status;
    }
    if (limits->title_max_bytes == 0) {
        return POST_ERR_ARG;
    }
    limit = limits->title_max_bytes;
    if (limit > POST_TEXT_OUTPUT_MAX) {
        limit = POST_TEXT_OUTPUT_MAX;
    }
    if (cap < limit) {
        return POST_ERR_SPACE;
    }
    *effective_limit = limit;
    return POST_OK;
}

static post_status post_validate_image_counts(const post_limits *limits, size_t cap) {
    if (limits->image_max > POST_IMAGES_MAX || limits->image_min > POST_IMAGES_MAX) {
        return POST_ERR_BOUND;
    }
    if (limits->accepted_count > POST_ACCEPTED_VARIANTS_MAX) {
        return POST_ERR_BOUND;
    }
    if (limits->image_min > limits->image_max) {
        return POST_ERR_ARG;
    }
    if (limits->require_variant == 1u && limits->accepted_count == 0) {
        return POST_ERR_ARG;
    }
    return cap < limits->image_max ? POST_ERR_SPACE : POST_OK;
}

post_status post_validate_image_limits(const post_limits *limits, size_t cap) {
    post_status status;
    size_t index;
    if (limits == NULL || limits->require_variant > 1u) {
        return POST_ERR_ARG;
    }
    status = post_validate_image_counts(limits, cap);
    for (index = 0; status == POST_OK && index < limits->accepted_count; index++) {
        status = post_validate_variant_slice(limits->accepted_variants[index]);
    }
    return status;
}
