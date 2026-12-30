#include "systems/posting/channels/facebook/facebook_request.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

enum { HEX_DIGIT_BITS = 4, HEX_DIGIT_MASK = 0x0F };

_Static_assert((int)FACEBOOK_SERVICE == (int)POSTING_PICTURE_FORM_FACEBOOK, "the picture rule means this service");
_Static_assert((int)POSTING_PICTURE_FORM_FACEBOOK_TAKES == (1 << (int)POSTING_PICTURE_FORM_JPEG | 1 << (int)POSTING_PICTURE_FORM_PNG |
                                                            1 << (int)POSTING_PICTURE_FORM_GIF | 1 << (int)POSTING_PICTURE_FORM_BMP |
                                                            1 << (int)POSTING_PICTURE_FORM_TIFF),
               "the picture formats this adapter states");

static bool is_supported_operation(uint16_t operation) {
    return operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE ||
           operation == CHANNELS_OP_CHECK;
}

static uint32_t text_char_limit(const editorial_channel_desc *desc, bool is_photo) {
    uint32_t limit;
    if (desc == NULL) return FACEBOOK_TEXT_MAX_CHARS;
    if ((desc->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0) return 0u;
    limit = is_photo ? desc->caption_max_chars : desc->text_max_chars;
    return limit == 0u ? (uint32_t)FACEBOOK_TEXT_MAX_CHARS : limit;
}

static bool is_unreserved_byte(unsigned char byte_val) {
    bool upper = byte_val >= (unsigned char)'A' && byte_val <= (unsigned char)'Z';
    bool lower = byte_val >= (unsigned char)'a' && byte_val <= (unsigned char)'z';
    bool digit = byte_val >= (unsigned char)'0' && byte_val <= (unsigned char)'9';
    return upper || lower || digit || byte_val == (unsigned char)'-' || byte_val == (unsigned char)'.' ||
           byte_val == (unsigned char)'_' || byte_val == (unsigned char)'~';
}

bool facebook_request_encode_form_value(core_buf_t *sink, core_str_t value) {
    static const char hex_digits[] = "0123456789ABCDEF";
    if (sink == NULL || (value.ptr == NULL && value.len > 0)) return false;
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte_val = (unsigned char)value.ptr[index];
        if (is_unreserved_byte(byte_val)) {
            core_buf_put_char(sink, (char)value.ptr[index]);
        } else {
            char escaped[] = {'%', hex_digits[byte_val >> HEX_DIGIT_BITS], hex_digits[byte_val & HEX_DIGIT_MASK]};
            core_buf_put(sink, escaped, sizeof escaped);
        }
    }
    return !core_buf_overflow(sink);
}

facebook_build_reason facebook_request_check_text(core_str_t message, const editorial_channel_desc *desc, bool is_photo) {
    size_t char_count = 0;
    uint32_t char_limit = text_char_limit(desc, is_photo);
    if (message.ptr == NULL && message.len > 0) return FACEBOOK_BUILD_BAD_UTF8;
    if (message.len == 0) return is_photo ? FACEBOOK_BUILD_OK : FACEBOOK_BUILD_EMPTY_TEXT;
    if (!facebook_count_utf8_chars(message, &char_count)) return FACEBOOK_BUILD_BAD_UTF8;
    if (char_limit > 0u && char_count > char_limit) return FACEBOOK_BUILD_TEXT_TOO_LONG;
    if (message.len > FACEBOOK_V1_TEXT_MAX_BYTES) return FACEBOOK_BUILD_TEXT_TOO_LONG;
    return FACEBOOK_BUILD_OK;
}

static facebook_build_reason check_page_target(const facebook_request_input *input) {
    if (input->use_identity_template) return FACEBOOK_BUILD_OK;
    if (input->page_id.len > FACEBOOK_PAGE_ID_MAX_BYTES || !facebook_is_digits(input->page_id)) {
        return FACEBOOK_BUILD_BAD_PAGE_ID;
    }
    return FACEBOOK_BUILD_OK;
}

static facebook_build_reason check_post_target(const facebook_request_input *input) {
    core_str_t page = input->use_identity_template ? (core_str_t){NULL, 0} : input->page_id;
    bool is_ours = facebook_is_post_id(input->post_id) && facebook_is_post_of(input->post_id, page);
    return is_ours ? FACEBOOK_BUILD_OK : FACEBOOK_BUILD_BAD_POST_ID;
}

static facebook_build_reason check_schedule(uint32_t ahead_s, const editorial_channel_desc *desc) {
    uint32_t min_s = FACEBOOK_SCHED_MIN_S;
    uint32_t max_s = FACEBOOK_SCHED_MAX_S;
    if (ahead_s == 0u) return FACEBOOK_BUILD_OK;
    if (desc != NULL && desc->sched_min_s > 0u) min_s = desc->sched_min_s;
    if (desc != NULL && desc->sched_max_s > 0u) max_s = desc->sched_max_s;
    if (ahead_s < min_s || ahead_s > max_s) return FACEBOOK_BUILD_BAD_SCHEDULE;
    return FACEBOOK_BUILD_OK;
}

static facebook_build_reason check_send(const facebook_request_input *input, const editorial_channel_desc *desc) {
    facebook_build_reason reason = check_page_target(input);
    if (reason != FACEBOOK_BUILD_OK) return reason;
    if (input->is_photo && !facebook_is_https_url(input->image_url, FACEBOOK_IMAGE_URL_MAX_BYTES)) {
        return FACEBOOK_BUILD_BAD_URL;
    }
    if (!input->is_photo && input->link.len > 0 && !facebook_is_https_url(input->link, FACEBOOK_LINK_MAX_BYTES)) {
        return FACEBOOK_BUILD_BAD_URL;
    }
    reason = check_schedule(input->schedule_ahead_s, desc);
    if (reason != FACEBOOK_BUILD_OK) return reason;
    return facebook_request_check_text(input->message, desc, input->is_photo);
}

facebook_build_reason facebook_request_validate_input(const facebook_request_input *input,
                                                    const editorial_channel_desc *desc) {
    if (input->service != FACEBOOK_SERVICE) return FACEBOOK_BUILD_BAD_SERVICE;
    if (!is_supported_operation(input->operation)) return FACEBOOK_BUILD_UNSUPPORTED_OP;
    if (input->operation == CHANNELS_OP_CHECK) return check_page_target(input);
    if (input->operation == CHANNELS_OP_DELETE) return check_post_target(input);
    if (input->operation == CHANNELS_OP_EDIT) {
        if (check_post_target(input) != FACEBOOK_BUILD_OK) return FACEBOOK_BUILD_BAD_POST_ID;
        return facebook_request_check_text(input->message, desc, false);
    }
    return check_send(input, desc);
}

uint32_t facebook_refuse_code(facebook_build_reason reason) {
    if (reason == FACEBOOK_BUILD_OK) return CHANNELS_REFUSE_NONE;
    if (reason == FACEBOOK_BUILD_UNSUPPORTED_OP) return CHANNELS_REFUSE_UNSUPPORTED_OP;
    if (reason == FACEBOOK_BUILD_EMPTY_TEXT || reason == FACEBOOK_BUILD_BAD_UTF8 ||
        reason == FACEBOOK_BUILD_BAD_URL) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    if (reason == FACEBOOK_BUILD_TEXT_TOO_LONG || reason == FACEBOOK_BUILD_BODY_TOO_LONG ||
        reason == FACEBOOK_BUILD_TEMPLATE_ERR) {
        return CHANNELS_REFUSE_OVER_LIMIT;
    }
    return CHANNELS_REFUSE_BAD_ROUTE;
}

const char *facebook_build_reason_text(facebook_build_reason reason) {
    static const char *const texts[] = {
        "ok",
        "bad service",
        "unsupported operation",
        "invalid page id",
        "invalid post id",
        "message is empty",
        "invalid utf8 text",
        "text exceeds limit",
        "encoded body exceeds limit",
        "invalid https url",
        "schedule window out of range",
        "template build failed",
    };
    size_t idx = (size_t)reason;
    return idx < sizeof texts / sizeof texts[0] ? texts[idx] : "unknown build error";
}
