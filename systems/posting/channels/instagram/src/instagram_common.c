#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/channels/instagram/src/instagram_part.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

_Static_assert((int)INSTAGRAM_SERVICE == (int)POSTING_PICTURE_FORM_INSTAGRAM, "the picture rule means this service");
_Static_assert((int)POSTING_PICTURE_FORM_INSTAGRAM_TAKES == 1 << (int)POSTING_PICTURE_FORM_JPEG,
               "the picture formats this adapter states");

static const char api_host_text[] = "graph.instagram.com";
static const char api_version_text[] = "/v26.0";
static const char secret_token_text[] = "IG_ACCESS_TOKEN";
static const char identity_user_text[] = "IG_USER_ID";
static const char hex_upper_digits[] = "0123456789ABCDEF";
static const char https_scheme[] = "https://";

enum {
    HEX_DIGIT_BITS = 4,
    HEX_DIGIT_MASK = 0x0F,
    HTTPS_SCHEME_BYTES = sizeof https_scheme - 1,
    HOST_NAME_BYTES_MAX = 253,
    PORT_DIGITS_MAX = sizeof "65535" - 1
};

core_str_t instagram_api_host(void) {
    return core_str_from_cstr(api_host_text);
}

core_str_t instagram_api_version(void) {
    return core_str_from_cstr(api_version_text);
}

core_str_t instagram_secret_access_token(void) {
    return core_str_from_cstr(secret_token_text);
}

core_str_t instagram_identity_user_id(void) {
    return core_str_from_cstr(identity_user_text);
}

instagram_limits instagram_limits_from_desc(const editorial_channel_desc *desc) {
    instagram_limits limits = {
        .caption_max_chars = INSTAGRAM_CAPTION_MAX_CHARS,
        .hashtag_max = INSTAGRAM_HASHTAG_MAX,
        .mention_max = INSTAGRAM_MENTION_MAX,
    };
    if (desc == NULL) return limits;
    if (desc->caption_max_chars > 0) limits.caption_max_chars = desc->caption_max_chars;
    else if (desc->text_max_chars > 0) limits.caption_max_chars = desc->text_max_chars;
    if (desc->hashtag_max > 0) limits.hashtag_max = desc->hashtag_max;
    return limits;
}

static bool is_ascii_word_byte(unsigned char byte) {
    bool upper = byte >= 'A' && byte <= 'Z';
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return upper || lower || digit || byte == '_';
}

static bool is_word_start_byte(const unsigned char *bytes, size_t len, size_t pos) {
    if (pos + 1 >= len) return false;
    if (pos > 0 && (is_ascii_word_byte(bytes[pos - 1]) || bytes[pos - 1] >= UTF8_ONE_BYTE_LIMIT)) return false;
    return is_ascii_word_byte(bytes[pos + 1]) || bytes[pos + 1] >= UTF8_ONE_BYTE_LIMIT;
}

static void count_marker(const unsigned char *bytes, size_t len, size_t pos, instagram_caption_stats *stats) {
    if (!is_word_start_byte(bytes, len, pos)) return;
    if (bytes[pos] == '#') stats->hashtags++;
    else if (bytes[pos] == '@') stats->mentions++;
}

instagram_caption_stats instagram_measure_caption(core_str_t caption) {
    instagram_caption_stats stats;
    size_t pos = 0;
    const unsigned char *bytes = (const unsigned char *)caption.ptr;
    memset(&stats, 0, sizeof stats);
    if (caption.len > 0 && caption.ptr == NULL) return stats;
    stats.valid_utf8 = true;
    while (pos < caption.len) {
        size_t step = json_utf8_seq_len(bytes + pos, caption.len - pos);
        if (step == 0) {
            stats.valid_utf8 = false;
            return stats;
        }
        if (step == 1) count_marker(bytes, caption.len, pos, &stats);
        stats.codepoints++;
        pos += step;
    }
    return stats;
}

instagram_refuse_reason instagram_check_caption(core_str_t caption, const instagram_limits *limits) {
    instagram_limits used = limits != NULL ? *limits : instagram_limits_from_desc(NULL);
    instagram_caption_stats stats = instagram_measure_caption(caption);
    if (!stats.valid_utf8) return INSTAGRAM_REFUSE_BAD_UTF8;
    if (used.caption_max_chars > 0 && stats.codepoints > used.caption_max_chars) {
        return INSTAGRAM_REFUSE_CAPTION_TOO_LONG;
    }
    if (used.hashtag_max > 0 && stats.hashtags > used.hashtag_max) return INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS;
    if (used.mention_max > 0 && stats.mentions > used.mention_max) return INSTAGRAM_REFUSE_TOO_MANY_MENTIONS;
    return INSTAGRAM_REFUSE_NONE;
}

static bool is_unreserved(unsigned char byte) {
    if (is_ascii_word_byte(byte)) return true;
    return byte == '-' || byte == '.' || byte == '~';
}

static bool pct_append(core_buf_t *dest, core_str_t value) {
    const unsigned char *bytes = (const unsigned char *)value.ptr;
    for (size_t pos = 0; pos < value.len; pos++) {
        unsigned char byte = bytes[pos];
        if (is_unreserved(byte)) {
            core_buf_put_char(dest, value.ptr[pos]);
        } else {
            char triple[3] = {'%', hex_upper_digits[byte >> HEX_DIGIT_BITS], hex_upper_digits[byte & HEX_DIGIT_MASK]};
            core_buf_put(dest, triple, sizeof triple);
        }
        if (core_buf_overflow(dest)) return false;
    }
    return true;
}

bool instagram_form_encode_pair(core_buf_t *dest, core_str_t key, core_str_t value, bool first) {
    if (dest == NULL || key.len == 0 || key.ptr == NULL) return false;
    if (value.len > 0 && value.ptr == NULL) return false;
    if (!first) core_buf_put_char(dest, '&');
    if (!pct_append(dest, key)) return false;
    core_buf_put_char(dest, '=');
    return pct_append(dest, value) && !core_buf_overflow(dest);
}

static bool is_host_byte(unsigned char byte) {
    return is_ascii_word_byte(byte) || byte == '-' || byte == '.';
}

static bool url_bytes_clean(core_str_t url) {
    for (size_t pos = 0; pos < url.len; pos++) {
        unsigned char byte = (unsigned char)url.ptr[pos];
        if (!core_ascii_visible(byte) || byte == '\\') return false;
    }
    return true;
}

static bool valid_port(core_str_t port_text) {
    uint32_t port = 0;
    if (port_text.len == 0 || port_text.len > PORT_DIGITS_MAX || port_text.ptr[0] == '0') return false;
    return posting_media_parse_u32(port_text, &port) && port >= 1u && port <= UINT16_MAX;
}

static bool valid_authority(core_str_t auth) {
    size_t colon = auth.len;
    if (auth.len == 0) return false;
    for (size_t pos = 0; pos < auth.len; pos++) {
        unsigned char byte = (unsigned char)auth.ptr[pos];
        if (byte == ':') { colon = pos; break; }
        if (!is_host_byte(byte)) return false;
    }
    if (colon == 0 || colon > HOST_NAME_BYTES_MAX) return false;
    if (colon == auth.len) return true;
    return valid_port((core_str_t){auth.ptr + colon + 1, auth.len - colon - 1});
}

bool instagram_https_url_valid(core_str_t url) {
    core_str_t rest;
    size_t slash = 0;
    if (url.ptr == NULL || url.len <= HTTPS_SCHEME_BYTES || url.len > INSTAGRAM_IMAGE_URL_MAX) return false;
    if (!core_str_starts_with(url, core_str_from_cstr(https_scheme))) return false;
    if (!url_bytes_clean(url)) return false;
    rest = (core_str_t){url.ptr + HTTPS_SCHEME_BYTES, url.len - HTTPS_SCHEME_BYTES};
    while (slash < rest.len && rest.ptr[slash] != '/') slash++;
    if (slash == rest.len) return false;
    return valid_authority((core_str_t){rest.ptr, slash});
}

bool instagram_carousel_index(const instagram_call_record *record, uint8_t *index_out) {
    if (record == NULL || index_out == NULL) return false;
    if (record->operation != CHANNELS_OP_SEND || record->step != CHANNELS_STEP_CONTAINER) return false;
    if (record->ref_bytes == 0) {
        *index_out = 0;
        return true;
    }
    if (record->ref_bytes != 1) return false;
    return posting_media_item_digit((unsigned char)record->ref[0], index_out);
}

bool instagram_call_is_carousel_container(const instagram_call_record *record) {
    static const char carousel[] = "carousel";
    if (record == NULL || record->operation != CHANNELS_OP_SEND || record->step != CHANNELS_STEP_CONTAINER) return false;
    if (record->ref_bytes != sizeof carousel - 1) return false;
    return memcmp(record->ref, carousel, sizeof carousel - 1) == 0;
}

bool instagram_call_is_carousel_item(const instagram_call_record *record) {
    uint8_t index = 0;
    if (record == NULL || record->operation != CHANNELS_OP_SEND) return false;
    if (instagram_call_is_carousel_container(record)) return false;
    return instagram_carousel_index(record, &index);
}
