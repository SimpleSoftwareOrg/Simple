#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/url/url.h"
#include "systems/posting/channels/viber/src/viber_request_part.h"

void viber_request_default_limits(viber_limits *out_limits) {
    memset(out_limits, 0, sizeof *out_limits);
    out_limits->text_max_chars = VIBER_TEXT_MAX_DEFAULT;
    out_limits->caption_max_chars = VIBER_CAPTION_MAX_DESC;
    out_limits->image_max_bytes = VIBER_IMAGE_MAX_BYTES;
    out_limits->media_url_max_bytes = VIBER_MEDIA_URL_MAX;
    out_limits->media_formats = EDITORIAL_MEDIA_JPEG;
    out_limits->image_max = VIBER_IMAGE_MAX_COUNT;
    out_limits->text_unlimited = 0;
}

static void apply_text_limits(const editorial_channel_desc *desc, viber_limits *out_limits) {
    if ((desc->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0) {
        out_limits->text_unlimited = 1;
        out_limits->text_max_chars = 0;
        out_limits->caption_max_chars = 0;
        return;
    }
    if (desc->text_max_chars > 0) out_limits->text_max_chars = desc->text_max_chars;
    if (desc->caption_max_chars > 0) out_limits->caption_max_chars = desc->caption_max_chars;
}

void viber_request_limits_of(const editorial_channel_desc *desc, viber_limits *out_limits) {
    viber_request_default_limits(out_limits);
    if (desc == NULL) return;
    apply_text_limits(desc, out_limits);
    if (desc->image_max_bytes > 0) out_limits->image_max_bytes = desc->image_max_bytes;
    if (desc->media_formats != 0) out_limits->media_formats = desc->media_formats;
    if ((desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0 && desc->image_max > 0) {
        out_limits->image_max = desc->image_max;
    }
}

bool viber_request_count_chars(core_str_t text, uint32_t *out_chars) {
    size_t offset = 0;
    uint32_t count = 0;
    unsigned char sample[UTF8_MAX_LENGTH];
    if (out_chars == NULL) return false;
    if (text.ptr == NULL && text.len > 0) return false;
    while (offset < text.len) {
        size_t avail = text.len - offset;
        size_t take = avail < sizeof sample ? avail : sizeof sample;
        size_t step;
        memcpy(sample, text.ptr + offset, take);
        step = json_utf8_seq_len(sample, take);
        if (step == 0 || step > avail) return false;
        offset += step;
        count += 1;
    }
    *out_chars = count;
    return true;
}

bool viber_request_escape_json(core_buf_t *out_buf, core_str_t text) {
    json_writer_t writer;
    if (!json_w_init(&writer, out_buf)) return false;
    json_w_string(&writer, text);
    return json_w_done(&writer);
}

bool viber_request_valid_member(core_str_t member) {
    if (member.len == 0 || member.len > VIBER_MEMBER_ID_MAX || member.ptr == NULL) return false;
    for (size_t idx = 0; idx < member.len; idx++) {
        unsigned char byte_val = (unsigned char)member.ptr[idx];
        if (byte_val < 0x21 || byte_val > 0x7E) return false;
    }
    return true;
}

bool viber_request_valid_media_url(core_str_t url, uint32_t max_bytes) {
    http_url_t parsed;
    if (url.ptr == NULL || url.len <= 8u || url.len > max_bytes) return false;
    if (memcmp(url.ptr, "https://", 8u) != 0) return false;
    return http_url_split(url, &parsed) == HTTP_OK;
}

static unsigned char viber_ascii_fold(unsigned char byte) {
    unsigned char result = byte;
    if (byte >= 'A' && byte <= 'Z') {
        unsigned int folded = (unsigned int)byte + 0x20u;
        memcpy(&result, &folded, 1u);
    }
    return result;
}

static bool viber_suffix_is(const char *text, size_t len, const char *suffix, size_t suffix_len) {
    if (len < suffix_len) return false;
    for (size_t idx = 0; idx < suffix_len; idx++) {
        unsigned char left = viber_ascii_fold((unsigned char)text[len - suffix_len + idx]);
        if (left != (unsigned char)suffix[idx]) return false;
    }
    return true;
}

bool viber_request_valid_picture_url(core_str_t url, uint32_t max_bytes) {
    http_url_t parsed;
    size_t prefix_len;
    if (!viber_request_valid_media_url(url, max_bytes)) return false;
    if (http_url_split(url, &parsed) != HTTP_OK) return false;
    prefix_len = parsed.target.len;
    for (size_t idx = 0; idx < parsed.target.len; idx++) {
        if (parsed.target.ptr[idx] == '?') {
            prefix_len = idx;
            break;
        }
    }
    if (viber_suffix_is(parsed.target.ptr, prefix_len, ".jpeg", 5u)) return true;
    return viber_suffix_is(parsed.target.ptr, prefix_len, ".jpg", 4u);
}

uint32_t viber_request_image_refusal(viber_image_reason reason) {
    if (reason == VIBER_IMAGE_OK) return CHANNELS_REFUSE_NONE;
    if (reason == VIBER_IMAGE_COUNT_OVER_LIMIT || reason == VIBER_IMAGE_REFERENCE_OVER_LIMIT) {
        return CHANNELS_REFUSE_OVER_LIMIT;
    }
    return CHANNELS_REFUSE_CONTENT_MISSING;
}

static viber_image_reason viber_image_url_reason(const posting_content_image *img, const viber_limits *limits) {
    if (img->url_len > limits->media_url_max_bytes) return VIBER_IMAGE_REFERENCE_OVER_LIMIT;
    if ((limits->media_formats & (EDITORIAL_MEDIA_JPEG | EDITORIAL_MEDIA_ANY)) == 0) {
        return VIBER_IMAGE_FORMAT_NOT_ACCEPTED;
    }
    if (!viber_request_valid_media_url((core_str_t){img->url, img->url_len}, limits->media_url_max_bytes)) {
        return VIBER_IMAGE_MISSING;
    }
    if (!viber_request_valid_picture_url((core_str_t){img->url, img->url_len}, limits->media_url_max_bytes)) {
        return VIBER_IMAGE_NOT_JPEG;
    }
    return VIBER_IMAGE_OK;
}

viber_image_reason viber_request_check_image(const posting_content_view *content,
                                             const editorial_channel_desc *desc) {
    viber_limits limits;
    viber_request_limits_of(desc, &limits);
    if (content == NULL) return VIBER_IMAGE_MISSING;
    if (content->image_count > limits.image_max) return VIBER_IMAGE_COUNT_OVER_LIMIT;
    if (content->images[0].has_url == 0 || content->images[0].url_len == 0) return VIBER_IMAGE_MISSING;
    return viber_image_url_reason(&content->images[0], &limits);
}

static uint32_t check_operation(uint16_t operation) {
    if (operation == CHANNELS_OP_SEND) return CHANNELS_REFUSE_NONE;
    return CHANNELS_REFUSE_UNSUPPORTED_OP;
}

static uint32_t resolve_member(const posting_content_view *content, const channels_call_arg *arg,
                               viber_request_work *work) {
    core_str_t candidate = posting_content_find_route_id(content, EDITORIAL_ROUTE_ID_MEMBER);
    if (candidate.len == 0 && arg->ref_bytes > 0) {
        if (arg->ref_bytes > CHANNELS_CALL_REF_MAX) return CHANNELS_REFUSE_BAD_ROUTE;
        candidate.ptr = arg->ref;
        candidate.len = arg->ref_bytes;
    }
    if (!viber_request_valid_member(candidate)) return CHANNELS_REFUSE_BAD_ROUTE;
    memcpy(work->member_room, candidate.ptr, candidate.len);
    work->plan.member.ptr = work->member_room;
    work->plan.member.len = candidate.len;
    return CHANNELS_REFUSE_NONE;
}

static uint32_t check_media_fields(const posting_content_view *content, const editorial_channel_desc *desc,
                                   core_str_t *out_media) {
    viber_image_reason reason = viber_request_check_image(content, desc);
    if (reason != VIBER_IMAGE_OK) return viber_request_image_refusal(reason);
    *out_media = (core_str_t){content->images[0].url, content->images[0].url_len};
    return CHANNELS_REFUSE_NONE;
}

static uint32_t check_text_chars(core_str_t text, const viber_limits *limits, bool has_media,
                                 core_str_t *out_text) {
    uint32_t chars = 0;
    uint32_t limit = has_media ? limits->caption_max_chars : limits->text_max_chars;
    if (!has_media && text.len == 0) return CHANNELS_REFUSE_CONTENT_MISSING;
    if (!viber_request_count_chars(text, &chars)) return CHANNELS_REFUSE_CONTENT_MISSING;
    if (limits->text_unlimited == 0 && chars > limit) return CHANNELS_REFUSE_OVER_LIMIT;
    *out_text = text;
    return CHANNELS_REFUSE_NONE;
}

static uint32_t check_draft_content(const posting_content_view *content, const editorial_channel_desc *desc,
                                    viber_request_work *work) {
    uint32_t err;
    if (content->text.len > EDITORIAL_TEXT_MAX) return CHANNELS_REFUSE_OVER_LIMIT;
    work->plan.has_media = content->image_count > 0;
    if (work->plan.has_media) {
        err = check_media_fields(content, desc, &work->plan.media);
        if (err != CHANNELS_REFUSE_NONE) return err;
    }
    return check_text_chars(content->text, &work->limits, work->plan.has_media, &work->plan.text);
}

static uint32_t check_service_and_op(const posting_content_view *content, const outcall_go *event) {
    if (event->service != VIBER_SERVICE) return CHANNELS_REFUSE_BAD_ROUTE;
    if (content->has_desc != 0 && content->desc.service != 0 && content->desc.service != VIBER_SERVICE) {
        return CHANNELS_REFUSE_BAD_ROUTE;
    }
    return check_operation(event->operation);
}

static bool content_matches(const posting_content_view *content, const channels_call_arg *arg) {
    if (arg->channel != 0 && content->channel != 0 && content->channel != arg->channel) return false;
    return memcmp(content->pub_id, arg->pub_id, CHANNELS_ID_BYTES) == 0 && content->revision == arg->revision;
}

uint32_t viber_request_check_go(const posting_content_view *content, const outcall_go *event,
                                viber_request_work *work) {
    channels_call_arg arg;
    const editorial_channel_desc *desc;
    uint32_t err;
    if (content == NULL) return CHANNELS_REFUSE_CONTENT_MISSING;
    desc = content->has_desc != 0 ? &content->desc : NULL;
    err = check_service_and_op(content, event);
    if (err != CHANNELS_REFUSE_NONE) return err;
    memcpy(&arg, event->arg, sizeof arg);
    if (arg.step != CHANNELS_STEP_SINGLE) return CHANNELS_REFUSE_UNSUPPORTED_OP;
    if (!content_matches(content, &arg) || content->approved == 0) return CHANNELS_REFUSE_CONTENT_MISSING;
    viber_request_limits_of(desc, &work->limits);
    err = resolve_member(content, &arg, work);
    if (err != CHANNELS_REFUSE_NONE) return err;
    return check_draft_content(content, desc, work);
}
