#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"

enum {
    POSTING_PAGE_CHECK_HEX_BYTES = 32
};

static bool posting_page_check_eq_cstr(core_str_t text, const char *word) {
    size_t need = strlen(word);
    return text.len == need && memcmp(text.ptr, word, need) == 0;
}

static bool posting_page_check_parse_u64(core_str_t text, uint64_t *out) {
    uint64_t val = 0u;
    if (text.len == 0u) {
        return false;
    }
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint64_t digit;
        if (byte < '0' || byte > '9') {
            return false;
        }
        digit = (uint64_t)(byte - '0');
        if (val > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        val = val * 10u + digit;
    }
    *out = val;
    return true;
}

static bool posting_page_check_eq_masked(core_str_t plain, core_str_t raw) {
    if (plain.len != raw.len || plain.ptr == NULL || raw.ptr == NULL) {
        return false;
    }
    for (size_t index = 0u; index < plain.len; index++) {
        unsigned char byte = 0u;
        unsigned char expected = ' ';
        unsigned char got = 0u;
        memcpy(&byte, raw.ptr + index, 1u);
        memcpy(&got, plain.ptr + index, 1u);
        if (byte >= 0x20u && byte != 0x7Fu) {
            expected = byte;
        }
        if (got != expected) {
            return false;
        }
    }
    return true;
}

static bool posting_page_check_hex_eq(core_str_t body, uint8_t present,
                                      const uint8_t value[POSTING_COLUMNS_ID_BYTES]) {
    uint8_t parsed[POSTING_COLUMNS_ID_BYTES];
    if (present == 0u || body.len != POSTING_PAGE_CHECK_HEX_BYTES) {
        return false;
    }
    if (!posting_fields_parse_hex(body, parsed, sizeof parsed)) {
        return false;
    }
    return memcmp(parsed, value, sizeof parsed) == 0;
}

static char posting_page_check_upper(char letter) {
    static const char upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    unsigned char byte = 0u;
    memcpy(&byte, &letter, 1u);
    if (byte >= 'a' && byte <= 'z') {
        return upper[byte - 'a'];
    }
    return letter;
}

static bool posting_page_check_lang(const posting_columns_show *show, core_str_t body) {
    if (show->item.lang.len != 2u || body.len != 2u || show->item.lang.ptr == NULL) {
        return false;
    }
    return posting_page_check_upper(body.ptr[0]) == posting_page_check_upper(show->item.lang.ptr[0]) &&
           posting_page_check_upper(body.ptr[1]) == posting_page_check_upper(show->item.lang.ptr[1]);
}

static bool posting_page_check_blob(const posting_columns_show *show, core_str_t body) {
    size_t marker = 0u;
    uint64_t bytes = 0u;
    if ((show->unread & POSTING_COLUMNS_UNREAD_TEXT) != 0u) {
        return false;
    }
    for (size_t index = 0u; index + 7u <= body.len; index++) {
        if (memcmp(body.ptr + index, " bytes=", 7u) == 0) {
            marker = index + 7u;
        }
    }
    if (marker == 0u || !posting_page_check_parse_u64((core_str_t){body.ptr + marker, body.len - marker}, &bytes)) {
        return false;
    }
    return bytes == (uint64_t)show->text.len;
}

static bool posting_page_check_images(const posting_page_said_context *ctx, core_str_t body) {
    uint32_t named = 1u;
    if ((ctx->show->unread & POSTING_COLUMNS_UNREAD_PICTURES) != 0u) {
        return false;
    }
    if (posting_page_check_eq_cstr(body, "none")) {
        return ctx->picture_written == 0u;
    }
    if (body.len == 0u) {
        return false;
    }
    for (size_t index = 0u; index < body.len; index++) {
        if (body.ptr[index] == ',') {
            named += 1u;
        }
    }
    return named == ctx->picture_written;
}

static bool posting_page_check_match_pic(const posting_page_said_context *ctx, core_str_t name, core_str_t addr) {
    for (uint32_t slot = 0u; slot < ctx->picture_written; slot++) {
        const posting_columns_picture *pic = &ctx->pictures[slot];
        if (pic->picture.len > 0u && posting_page_check_eq_masked(name, pic->name) &&
            posting_page_check_eq_masked(addr, pic->picture)) {
            return true;
        }
    }
    return false;
}

static bool posting_page_check_image(const posting_page_said_context *ctx, core_str_t body) {
    size_t gap = 0u;
    if ((ctx->show->unread & POSTING_COLUMNS_UNREAD_PICTURES) != 0u || ctx->pictures == NULL) {
        return false;
    }
    while (gap < body.len && body.ptr[gap] != ' ') {
        gap += 1u;
    }
    if (gap == 0u || gap + 1u >= body.len) {
        return false;
    }
    return posting_page_check_match_pic(ctx, (core_str_t){body.ptr, gap},
                                        (core_str_t){body.ptr + gap + 1u, body.len - gap - 1u});
}

static bool posting_page_check_pub(const posting_page_said_context *ctx, core_str_t line) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t revision = 0u;
    if (ctx->places == NULL || ctx->place_says_ok == NULL) {
        return false;
    }
    if (!posting_page_pub_parse_head(line, pub_id, &revision)) {
        return false;
    }
    for (uint32_t index = 0u; index < ctx->place_written; index++) {
        if (ctx->places[index].has_item_id == 0u || ctx->place_says_ok[index] == 0u) {
            continue;
        }
        if (ctx->places[index].version == revision && ctx->places[index].says.len > 0u &&
            memcmp(ctx->places[index].item_id, pub_id, EDITORIAL_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static bool posting_page_check_part_first(const posting_columns_show *show, uint8_t target,
                                          core_str_t *cell, uint32_t *mask) {
    switch (target) {
    case POSTING_PART_STATE:
        *cell = show->state_says;
        return true;
    case POSTING_PART_REASON:
        *cell = show->item.needs;
        return true;
    case POSTING_PART_DO:
        *cell = show->item.step;
        return true;
    case POSTING_PART_PROPOSED:
        *cell = show->item.leaves_words;
        *mask = POSTING_COLUMNS_UNREAD_LEAVES;
        return true;
    default:
        return false;
    }
}

static bool posting_page_check_part_second(const posting_columns_show *show, uint8_t target,
                                           core_str_t *cell, uint32_t *mask) {
    switch (target) {
    case POSTING_PART_AFTER:
        *cell = show->deed_words;
        *mask = POSTING_COLUMNS_UNREAD_DEED;
        return true;
    case POSTING_PART_HASH:
        *cell = show->hash;
        *mask = POSTING_COLUMNS_UNREAD_HASH;
        return true;
    case POSTING_PART_BUTTON:
        *cell = show->button;
        *mask = POSTING_COLUMNS_UNREAD_BUTTON;
        return true;
    default:
        return false;
    }
}

static bool posting_page_check_part_cell(const posting_columns_show *show, uint8_t target,
                                         core_str_t *cell, uint32_t *mask) {
    *mask = 0u;
    if (target == POSTING_PART_WRITTEN) {
        *cell = show->written;
        return true;
    }
    if (target == POSTING_PART_PLACE) {
        *cell = show->goes_to;
        *mask = POSTING_COLUMNS_UNREAD_GOES_TO;
        return true;
    }
    return posting_page_check_part_first(show, target, cell, mask) ||
           posting_page_check_part_second(show, target, cell, mask);
}

bool posting_page_said_check_part(const posting_columns_show *show, uint8_t target, core_str_t body) {
    core_str_t cell = {NULL, 0u};
    uint32_t mask = 0u;
    if (!posting_page_check_part_cell(show, target, &cell, &mask)) {
        return false;
    }
    if ((show->unread & mask) != 0u || cell.ptr == NULL || cell.len == 0u) {
        return false;
    }
    return cell.len == body.len && memcmp(cell.ptr, body.ptr, body.len) == 0;
}

static bool posting_page_check_num_fact(const posting_page_said_context *ctx, uint8_t fact, core_str_t body) {
    uint64_t val = 0u;
    if (fact == POSTING_PAGE_FACT_CHANNEL) {
        return ctx->show->item.channel.len > 0u && posting_page_check_parse_u64(body, &val);
    }
    if (fact == POSTING_PAGE_FACT_REVISION) {
        return posting_page_check_parse_u64(body, &val) && val == (uint64_t)ctx->show->revision;
    }
    if (fact == POSTING_PAGE_FACT_MORE_PUBS) {
        return posting_page_check_parse_u64(body, &val) && val > 0u && val == (uint64_t)ctx->place_rest;
    }
    return false;
}

static bool posting_page_check_event_fact(const posting_columns_show *show, uint8_t fact, core_str_t body) {
    if (fact == POSTING_PAGE_FACT_TITLE) {
        return (show->unread & POSTING_COLUMNS_UNREAD_TITLE) == 0u && show->item.title.len > 0u &&
               posting_page_check_eq_masked(body, show->item.title);
    }
    if (fact == POSTING_PAGE_FACT_DATE) {
        return (show->unread & POSTING_COLUMNS_UNREAD_DAY) == 0u && show->has_day != 0u && body.len > 0u;
    }
    return false;
}

static bool posting_page_check_channel_name(const posting_columns_show *show, core_str_t body) {
    char expected[POSTING_COLUMNS_CHANNEL_BYTES];
    core_str_t built;
    if (show->item.channel.len == 0u || body.len == 0u || body.len > POSTING_COLUMNS_CHANNEL_BYTES) {
        return false;
    }
    built = posting_columns_channel_words(body, 0u, expected, sizeof expected);
    return built.len == show->item.channel.len &&
           memcmp(built.ptr, show->item.channel.ptr, built.len) == 0;
}

static bool posting_page_check_span_fact(const posting_columns_show *show, uint8_t fact, core_str_t body) {
    if (posting_page_check_event_fact(show, fact, body)) {
        return true;
    }
    if (fact == POSTING_PAGE_FACT_STARTS) {
        return (show->unread & POSTING_COLUMNS_UNREAD_STARTS) == 0u && show->starts > 0 && body.len > 0u;
    }
    if (fact == POSTING_PAGE_FACT_ENDS) {
        return (show->unread & POSTING_COLUMNS_UNREAD_STARTS) == 0u && show->ends > 0 && body.len > 0u;
    }
    if (fact == POSTING_PAGE_FACT_CHANNEL_NAME) {
        return posting_page_check_channel_name(show, body);
    }
    return false;
}

bool posting_page_said_check_fact(const posting_page_said_context *ctx, uint8_t fact,
                                  core_str_t line, core_str_t body) {
    const posting_columns_show *show = ctx->show;
    if (fact == POSTING_PAGE_FACT_POST) return posting_page_check_hex_eq(body, show->item.has_post_id, show->item.post_id);
    if (fact == POSTING_PAGE_FACT_EVENT) return posting_page_check_hex_eq(body, show->has_event_id, show->event_id);
    if (fact == POSTING_PAGE_FACT_LANG) return posting_page_check_lang(show, body);
    if (fact == POSTING_PAGE_FACT_TEXT_BLOB) return posting_page_check_blob(show, body);
    if (fact == POSTING_PAGE_FACT_IMAGES) return posting_page_check_images(ctx, body);
    if (fact == POSTING_PAGE_FACT_IMAGE) return posting_page_check_image(ctx, body);
    if (fact == POSTING_PAGE_FACT_PUB) return posting_page_check_pub(ctx, line);
    if (posting_page_check_num_fact(ctx, fact, body)) return true;
    return posting_page_check_span_fact(show, fact, body);
}
