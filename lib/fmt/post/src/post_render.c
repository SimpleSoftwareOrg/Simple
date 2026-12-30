#include "lib/fmt/post/src/post_internal.h"

#include <string.h>

enum {
    POST_WEEKDAYS = 7,
    POST_MONTHS = 12,
    POST_DECIMAL_BASE = 10,
    POST_CENTS_PER_EURO = 100,
    POST_U64_DIGITS_MAX = 24,
    POST_DATE_SCRATCH_BYTES = 64,
    POST_DROP_STEPS = 5
};

typedef struct post_words {
    const char *weekdays[POST_WEEKDAYS];
    const char *months[POST_MONTHS];
    const char *lineup_label;
    const char *dress_label;
    const char *tickets_label;
    const char *free_word;
    const char *per_person;
    const char *per_couple;
    const char *currency;
} post_words;

static const post_words post_words_en = {
    {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"},
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
    "Lineup: ",
    "Dress code: ",
    "Tickets: ",
    "Free",
    " / person",
    " / couple",
    " EUR"
};

static const post_words post_words_bg = {
    {"Пон", "Вт", "Ср", "Чет", "Пет", "Съб", "Нед"},
    {"яну", "фев", "мар", "апр", "май", "юни", "юли", "авг", "сеп", "окт", "ное", "дек"},
    "Артисти: ",
    "Дрескод: ",
    "Билети: ",
    "Безплатно",
    " / човек",
    " / двойка",
    " EUR"
};

static const uint16_t post_drop_order[POST_DROP_STEPS] = {
    POST_PART_DRESS,
    POST_PART_PRICES,
    POST_PART_DJS,
    POST_PART_SHORT,
    POST_PART_DATE
};

static const post_words *post_words_for(uint8_t language) {
    return language == POST_LANG_BG ? &post_words_bg : &post_words_en;
}

void post_writer_init(post_writer *writer, char *data, size_t limit) {
    writer->data = data;
    writer->limit = limit;
    writer->len = 0;
    writer->overflow = 0;
    writer->language = 0;
}

void post_writer_bytes(post_writer *writer, const char *bytes, size_t len) {
    if (len == 0 || writer->overflow != 0) {
        return;
    }
    if (len > writer->limit - writer->len) {
        writer->overflow = 1;
        return;
    }
    memcpy(writer->data + writer->len, bytes, len);
    writer->len += len;
}

void post_writer_cstr(post_writer *writer, const char *text) {
    post_writer_bytes(writer, text, strlen(text));
}

void post_writer_char(post_writer *writer, char value) {
    post_writer_bytes(writer, &value, 1u);
}

static const char post_decimal_digits[] = "0123456789";

void post_writer_u64(post_writer *writer, uint64_t value) {
    char digits[POST_U64_DIGITS_MAX];
    size_t pos = POST_U64_DIGITS_MAX;
    uint64_t current = value;
    do {
        pos -= 1u;
        digits[pos] = post_decimal_digits[current % POST_DECIMAL_BASE];
        current /= POST_DECIMAL_BASE;
    } while (current > 0);
    post_writer_bytes(writer, digits + pos, POST_U64_DIGITS_MAX - pos);
}

void post_writer_two_digits(post_writer *writer, uint64_t value) {
    char pair[2];
    uint64_t clamped = value % (POST_DECIMAL_BASE * POST_DECIMAL_BASE);
    pair[0] = post_decimal_digits[clamped / POST_DECIMAL_BASE];
    pair[1] = post_decimal_digits[clamped % POST_DECIMAL_BASE];
    post_writer_bytes(writer, pair, sizeof pair);
}

void post_writer_prefix_utf8(post_writer *writer, const char *bytes, size_t len) {
    size_t kept = post_utf8_prefix(bytes, len, writer->limit - writer->len);
    post_writer_bytes(writer, bytes, kept);
}

static bool post_has_djs(core_str_t djs) {
    size_t index;
    for (index = 0; index < djs.len; index++) {
        if (djs.ptr[index] != '\n') {
            return true;
        }
    }
    return false;
}

static core_str_t post_short_for(const post_event *event, uint8_t language) {
    return language == POST_LANG_BG ? event->short_description_bg : event->short_description_en;
}

static core_str_t post_dress_for(const post_event *event, uint8_t language) {
    return language == POST_LANG_BG ? event->dress_code_bg : event->dress_code;
}

static uint16_t post_used_cut_bits(const post_event *event, const post_limits *limits) {
    uint16_t used = 0u;
    if ((event->cut_mask & POST_CUT_DJS) != 0u) {
        used |= POST_CUT_DJS;
    }
    if (limits->language == POST_LANG_BG) {
        used |= (event->cut_mask & POST_CUT_SHORT_BG) != 0u ? POST_CUT_SHORT_BG : 0u;
        used |= (event->cut_mask & POST_CUT_DRESS_BG) != 0u ? POST_CUT_DRESS_BG : 0u;
    } else {
        used |= (event->cut_mask & POST_CUT_SHORT_EN) != 0u ? POST_CUT_SHORT_EN : 0u;
        used |= (event->cut_mask & POST_CUT_DRESS_EN) != 0u ? POST_CUT_DRESS_EN : 0u;
    }
    if (limits->show_prices != 0u && (event->cut_mask & POST_CUT_TICKETS) != 0u) {
        used |= POST_CUT_TICKETS;
    }
    return used;
}

static uint32_t post_present_parts(const post_event *event, const post_limits *limits) {
    uint32_t parts = POST_PART_DATE;
    if (event->name.len > 0) {
        parts |= POST_PART_NAME;
    }
    if (post_short_for(event, limits->language).len > 0) {
        parts |= POST_PART_SHORT;
    }
    if (post_has_djs(event->djs)) {
        parts |= POST_PART_DJS;
    }
    if (post_dress_for(event, limits->language).len > 0) {
        parts |= POST_PART_DRESS;
    }
    if (limits->show_prices != 0u && event->ticket_count > 0) {
        parts |= POST_PART_PRICES;
    }
    return parts;
}

static void post_write_date(post_writer *writer, const post_local_date *date, const post_words *words) {
    post_writer_cstr(writer, words->weekdays[date->weekday]);
    post_writer_cstr(writer, ", ");
    post_writer_two_digits(writer, date->day);
    post_writer_char(writer, ' ');
    post_writer_cstr(writer, words->months[date->month - 1u]);
    post_writer_char(writer, ' ');
    post_writer_u64(writer, date->year);
    post_writer_cstr(writer, ", ");
    post_writer_two_digits(writer, date->hour);
    post_writer_char(writer, ':');
    post_writer_two_digits(writer, date->minute);
}

static void post_write_short_date(post_writer *writer, const post_local_date *date, const post_words *words) {
    post_writer_two_digits(writer, date->day);
    post_writer_char(writer, ' ');
    post_writer_cstr(writer, words->months[date->month - 1u]);
    post_writer_char(writer, ' ');
    post_writer_u64(writer, date->year);
}

static void post_write_djs(post_writer *writer, core_str_t djs, const post_words *words) {
    size_t start = 0;
    size_t offset = 0;
    bool first = true;
    post_writer_cstr(writer, words->lineup_label);
    while (offset <= djs.len) {
        bool is_end = offset == djs.len || djs.ptr[offset] == '\n';
        if (is_end && offset > start) {
            if (!first) {
                post_writer_cstr(writer, ", ");
            }
            post_writer_bytes(writer, djs.ptr + start, offset - start);
            first = false;
        }
        if (is_end) {
            start = offset + 1u;
        }
        offset += 1u;
    }
}

static void post_write_ticket(post_writer *writer, const post_ticket_row *row, uint8_t language) {
    const post_words *words = post_words_for(language);
    const char *label = language == POST_LANG_BG ? row->name_bg : row->name_en;
    size_t label_len = language == POST_LANG_BG ? row->name_bg_len : row->name_en_len;
    if (label_len > 0) {
        post_writer_bytes(writer, label, label_len);
        post_writer_cstr(writer, ": ");
    }
    if (row->price == 0) {
        post_writer_cstr(writer, words->free_word);
        return;
    }
    post_writer_u64(writer, (uint64_t)(row->price / POST_CENTS_PER_EURO));
    post_writer_char(writer, '.');
    post_writer_two_digits(writer, (uint64_t)(row->price % POST_CENTS_PER_EURO));
    post_writer_cstr(writer, words->currency);
    post_writer_cstr(writer, row->per_couple != 0u ? words->per_couple : words->per_person);
}

static void post_write_prices(post_writer *writer, const post_event *event, uint8_t language) {
    const post_words *words = post_words_for(language);
    size_t index;
    post_writer_cstr(writer, words->tickets_label);
    for (index = 0; index < event->ticket_count; index++) {
        if (index > 0) {
            post_writer_cstr(writer, "; ");
        }
        post_write_ticket(writer, &event->tickets[index], language);
    }
}

static void post_write_tail_part(post_writer *writer, uint32_t part, const post_event *event, uint8_t language) {
    const post_words *words = post_words_for(language);
    if (part == POST_PART_DJS) {
        post_write_djs(writer, event->djs, words);
        return;
    }
    if (part == POST_PART_DRESS) {
        core_str_t dress = post_dress_for(event, language);
        post_writer_cstr(writer, words->dress_label);
        post_writer_bytes(writer, dress.ptr, dress.len);
        return;
    }
    if (part == POST_PART_PRICES) {
        post_write_prices(writer, event, language);
    }
}

static void post_write_sep(post_writer *writer, uint32_t prev_part, uint32_t next_part) {
    if (prev_part == 0u) {
        return;
    }
    if (prev_part == POST_PART_NAME && next_part == POST_PART_DATE) {
        post_writer_char(writer, '\n');
        return;
    }
    post_writer_cstr(writer, "\n\n");
}

static void post_write_part(post_writer *writer, uint32_t part, const post_event *event, uint8_t language) {
    const post_words *words = post_words_for(language);
    if (part == POST_PART_NAME) {
        post_writer_bytes(writer, event->name.ptr, event->name.len);
        return;
    }
    if (part == POST_PART_DATE) {
        post_write_date(writer, &event->start_local, words);
        return;
    }
    if (part == POST_PART_SHORT) {
        core_str_t teaser = post_short_for(event, language);
        post_writer_bytes(writer, teaser.ptr, teaser.len);
        return;
    }
    post_write_tail_part(writer, part, event, language);
}

static bool post_render_parts(const post_event *event, uint8_t language, uint32_t kept, post_writer *writer) {
    static const uint32_t order[] = {
        POST_PART_NAME, POST_PART_DATE, POST_PART_SHORT, POST_PART_DJS, POST_PART_DRESS, POST_PART_PRICES
    };
    uint32_t prev_part = 0;
    size_t index;
    for (index = 0; index < sizeof order / sizeof order[0]; index++) {
        uint32_t part = order[index];
        if ((kept & part) == 0u) {
            continue;
        }
        post_write_sep(writer, prev_part, part);
        post_write_part(writer, part, event, language);
        prev_part = part;
    }
    return writer->overflow == 0u;
}

static size_t post_cut_last_part(const post_event *event, uint8_t language, char *out, size_t limit) {
    post_writer date_writer;
    post_writer out_writer;
    char date_buf[POST_DATE_SCRATCH_BYTES];
    post_writer_init(&out_writer, out, limit);
    if (event->name.len > 0) {
        post_writer_prefix_utf8(&out_writer, event->name.ptr, event->name.len);
        return out_writer.len;
    }
    post_writer_init(&date_writer, date_buf, sizeof date_buf);
    post_write_date(&date_writer, &event->start_local, post_words_for(language));
    post_writer_prefix_utf8(&out_writer, date_buf, date_writer.len);
    return out_writer.len;
}

static void post_apply_cut_status(post_text_result *result, uint16_t cut_used) {
    result->cut_fields_used = cut_used;
    if (cut_used != 0u) {
        result->status = POST_UNAPPROVABLE;
        result->reason = POST_REASON_CUT_FIELD;
        result->approvable = 0;
        return;
    }
    result->status = POST_OK;
    result->reason = POST_REASON_NONE;
    result->approvable = 1;
}

static post_text_result post_error_result(post_status status) {
    post_text_result result;
    memset(&result, 0, sizeof result);
    result.status = status;
    return result;
}

static bool post_try_render(const post_event *event, uint8_t language, uint32_t kept, post_writer *writer) {
    post_writer_init(writer, writer->data, writer->limit);
    writer->language = language;
    return post_render_parts(event, language, kept, writer);
}

static bool post_drop_until_fit(const post_event *event, uint32_t kept, post_writer *writer,
                                post_text_result *result) {
    size_t step;
    for (step = 0; step < POST_DROP_STEPS; step++) {
        uint32_t drop = post_drop_order[step];
        if ((kept & drop) == 0u || (kept & (~drop)) == 0u) {
            continue;
        }
        kept &= ~drop;
        result->dropped_parts |= post_drop_order[step];
        if (post_try_render(event, writer->language, kept, writer)) {
            result->length = writer->len;
            return true;
        }
    }
    return false;
}

static post_text_result post_fit_parts(const post_event *event, const post_limits *limits, char *out, size_t limit) {
    post_text_result result;
    post_writer writer;
    uint32_t kept = post_present_parts(event, limits);
    memset(&result, 0, sizeof result);
    post_writer_init(&writer, out, limit);
    writer.language = limits->language;
    if (post_try_render(event, limits->language, kept, &writer)) {
        result.length = writer.len;
        return result;
    }
    if (post_drop_until_fit(event, kept, &writer, &result)) {
        return result;
    }
    result.truncated = 1;
    result.length = post_cut_last_part(event, limits->language, out, limit);
    return result;
}

post_text_result post_format_text(const post_event *event, const post_limits *limits, char *out, size_t cap) {
    post_status status;
    size_t limit = 0;
    post_text_result result;
    if (out == NULL) {
        return post_error_result(POST_ERR_ARG);
    }
    status = post_validate_text_limits(limits, cap, &limit);
    if (status == POST_OK) {
        status = post_validate_event(event);
    }
    if (status != POST_OK) {
        return post_error_result(status);
    }
    result = post_fit_parts(event, limits, out, limit);
    post_apply_cut_status(&result, post_used_cut_bits(event, limits));
    return result;
}

static size_t post_cut_title_date(const post_local_date *date, uint8_t language, char *out, size_t limit) {
    char date_buf[POST_DATE_SCRATCH_BYTES];
    post_writer date_writer;
    post_writer out_writer;
    post_writer_init(&date_writer, date_buf, sizeof date_buf);
    post_write_short_date(&date_writer, date, post_words_for(language));
    post_writer_init(&out_writer, out, limit);
    post_writer_prefix_utf8(&out_writer, date_buf, date_writer.len);
    return out_writer.len;
}

static void post_try_name_only(const post_event *event, post_writer *writer, post_text_result *result) {
    result->dropped_parts = POST_PART_DATE;
    post_writer_init(writer, writer->data, writer->limit);
    post_writer_bytes(writer, event->name.ptr, event->name.len);
    if (writer->overflow == 0u) {
        result->length = writer->len;
        return;
    }
    result->truncated = 1;
    post_writer_init(writer, writer->data, writer->limit);
    post_writer_prefix_utf8(writer, event->name.ptr, event->name.len);
    result->length = writer->len;
}

static post_text_result post_render_named_title(const post_event *event, uint8_t language, char *out, size_t limit) {
    post_text_result result;
    post_writer writer;
    memset(&result, 0, sizeof result);
    post_writer_init(&writer, out, limit);
    post_writer_bytes(&writer, event->name.ptr, event->name.len);
    post_writer_cstr(&writer, " - ");
    post_write_short_date(&writer, &event->start_local, post_words_for(language));
    if (writer.overflow == 0u) {
        result.length = writer.len;
        return result;
    }
    post_try_name_only(event, &writer, &result);
    return result;
}

static post_text_result post_render_title(const post_event *event, uint8_t language, char *out, size_t limit) {
    post_text_result result;
    post_writer writer;
    if (event->name.len > 0) {
        return post_render_named_title(event, language, out, limit);
    }
    memset(&result, 0, sizeof result);
    post_writer_init(&writer, out, limit);
    post_write_short_date(&writer, &event->start_local, post_words_for(language));
    if (writer.overflow == 0u) {
        result.length = writer.len;
        return result;
    }
    result.truncated = 1;
    result.length = post_cut_title_date(&event->start_local, language, out, limit);
    return result;
}

post_text_result post_format_title(const post_event *event, const post_limits *limits, char *out, size_t cap) {
    post_status status;
    size_t limit = 0;
    post_text_result result;
    if (out == NULL) {
        return post_error_result(POST_ERR_ARG);
    }
    status = post_validate_title_limits(limits, cap, &limit);
    if (status == POST_OK) {
        status = post_validate_event(event);
    }
    if (status != POST_OK) {
        return post_error_result(status);
    }
    result = post_render_title(event, limits->language, out, limit);
    post_apply_cut_status(&result, 0u);
    return result;
}
