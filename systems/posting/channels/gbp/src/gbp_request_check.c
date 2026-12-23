#include "systems/posting/channels/gbp/src/gbp_request_part.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

_Static_assert((int)GBP_SERVICE == (int)POSTING_PICTURE_FORM_GOOGLE, "the picture rule means this service");
_Static_assert((int)POSTING_PICTURE_FORM_GOOGLE_TAKES == (1 << (int)POSTING_PICTURE_FORM_JPEG | 1 << (int)POSTING_PICTURE_FORM_PNG),
               "the picture formats this adapter states");

static bool safe_lang_char(unsigned char ch_val) {
    bool is_alpha = (ch_val >= 'a' && ch_val <= 'z') || (ch_val >= 'A' && ch_val <= 'Z'); bool is_digit = ch_val >= '0' && ch_val <= '9';
    return is_alpha || is_digit || ch_val == '-';
}

static bool safe_ref_char(unsigned char ch_val) {
    return safe_lang_char(ch_val) || ch_val == '_';
}

static bool valid_lang(core_str_t lang) {
    if (lang.len == 0) return true; if (lang.ptr == NULL || lang.len < 2 || lang.len > GBP_LANG_MAX_BYTES) return false;
    for (size_t idx = 0; idx < lang.len; idx++) {
        if (!safe_lang_char((unsigned char)lang.ptr[idx])) return false;
    }
    return true;
}

bool gbp_req_safe_ref(core_str_t ref) {
    if (ref.ptr == NULL || ref.len == 0 || ref.len > CHANNELS_CALL_REF_MAX) return false;
    for (size_t idx = 0; idx < ref.len; idx++) {
        if (!safe_ref_char((unsigned char)ref.ptr[idx])) return false;
    }
    return true;
}

gbp_req_reason gbp_req_check_go(const outcall_go *outgoing) {
    if (outgoing == NULL) return GBP_REQ_BAD_ARG; if (outgoing->service != GBP_SERVICE) return GBP_REQ_BAD_SERVICE;
    if (outgoing->operation < CHANNELS_OP_SEND || outgoing->operation > CHANNELS_OP_TOKEN_REFRESH) {
        return GBP_REQ_UNSUPPORTED_OP;
    }
    return GBP_REQ_OK;
}

gbp_req_reason gbp_req_check_times(const gbp_post_input *input, gbp_civil *start_local, gbp_civil *end_local) {
    if (input->has_local_time == 0) return GBP_REQ_NO_LOCAL_TIME;
    if (!gbp_utc_valid(input->start_utc) || !gbp_utc_valid(input->end_utc)) return GBP_REQ_BAD_TIME;
    if (input->end_utc <= input->start_utc) return GBP_REQ_BAD_TIME;
    if (!gbp_offset_valid(input->start_offset_s) || !gbp_offset_valid(input->end_offset_s)) return GBP_REQ_BAD_TIME;
    if (!gbp_utc_to_civil(input->start_utc, input->start_offset_s, start_local)) return GBP_REQ_BAD_TIME;
    if (!gbp_utc_to_civil(input->end_utc, input->end_offset_s, end_local)) return GBP_REQ_BAD_TIME; return GBP_REQ_OK;
}

static gbp_req_reason check_media_and_cta(const gbp_post_input *input) {
    if (input->media_count > GBP_MEDIA_MAX) return GBP_REQ_MEDIA_LIMIT;
    if (input->media_count == 1 && !gbp_valid_https_url(input->media_url)) return GBP_REQ_BAD_URL;
    if (input->media_count == 0 && input->media_url.len > 0) return GBP_REQ_BAD_URL;
    if (input->cta_url.len > 0 && !gbp_valid_https_url(input->cta_url)) return GBP_REQ_BAD_URL; return GBP_REQ_OK;
}

static gbp_req_reason check_target(const gbp_post_input *input, bool needs_name) {
    if (!needs_name) return GBP_REQ_OK;
    if (input->remote_name.len > 0) {
        return gbp_valid_post_name(input->remote_name) ? GBP_REQ_OK : GBP_REQ_BAD_NAME;
    }
    return gbp_req_safe_ref(input->post_id_ref) ? GBP_REQ_OK : GBP_REQ_BAD_NAME;
}

static bool title_fits(const gbp_post_input *input, size_t chars) {
    return input->is_written != 0 || (chars > 0 && chars <= GBP_TITLE_MAX_CHARS);
}

static gbp_req_reason check_text_limits(const gbp_post_input *input) {
    size_t summary_chars = 0; size_t title_chars = 0;
    if (!gbp_utf8_count(input->summary, &summary_chars)) return GBP_REQ_INVALID_UTF8;
    if (!gbp_utf8_count(input->title, &title_chars)) return GBP_REQ_INVALID_UTF8; if (summary_chars > GBP_SUMMARY_MAX_CHARS) return GBP_REQ_TEXT_LIMIT;
    return title_fits(input, title_chars) ? GBP_REQ_OK : GBP_REQ_TITLE_LIMIT;
}

gbp_req_reason gbp_request_check_post(const gbp_post_input *input, bool needs_name) {
    gbp_req_reason reason; gbp_civil start_local;
    gbp_civil end_local; if (input == NULL) return GBP_REQ_BAD_ARG;
    reason = check_target(input, needs_name); if (reason != GBP_REQ_OK) return reason;
    if (!valid_lang(input->lang)) return GBP_REQ_BAD_LANG; reason = check_text_limits(input);
    if (reason != GBP_REQ_OK) return reason; reason = check_media_and_cta(input);
    if (reason != GBP_REQ_OK) return reason;
    return input->is_written != 0 ? GBP_REQ_OK : gbp_req_check_times(input, &start_local, &end_local);
}
