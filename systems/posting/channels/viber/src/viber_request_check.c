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
    if (url.ptr == NULL || url.len == 0 || url.len > max_bytes) return false;
    return http_url_split(url, &parsed) == HTTP_OK;
}

static uint32_t check_operation(uint16_t operation) {
    if (operation == CHANNELS_OP_SEND) return VIBER_ERR_NONE;
    if (operation >= CHANNELS_OP_EDIT && operation <= CHANNELS_OP_PUBLISH_STEP) {
        return VIBER_ERR_NOT_SUPPORTED;
    }
    return VIBER_ERR_BAD_OPERATION;
}

static uint32_t resolve_member(const viber_config *config, const channels_call_arg *arg, viber_request_work *work) {
    core_str_t candidate = {NULL, 0};
    if (config->member_id_bytes > 0) {
        if (config->member_id_bytes > VIBER_MEMBER_ID_MAX) return VIBER_ERR_BAD_MEMBER_ID;
        candidate.ptr = config->member_id;
        candidate.len = config->member_id_bytes;
    } else if (arg->ref_bytes > 0) {
        if (arg->ref_bytes > CHANNELS_CALL_REF_MAX) return VIBER_ERR_BAD_MEMBER_ID;
        candidate.ptr = arg->ref;
        candidate.len = arg->ref_bytes;
    }
    if (!viber_request_valid_member(candidate)) return VIBER_ERR_BAD_MEMBER_ID;
    memcpy(work->member_room, candidate.ptr, candidate.len);
    work->plan.member.ptr = work->member_room;
    work->plan.member.len = candidate.len;
    return VIBER_ERR_NONE;
}

static uint32_t check_media_fields(const viber_draft *draft, const viber_limits *limits, core_str_t *out_media) {
    core_str_t media = {draft->media, draft->media_bytes};
    if (draft->image_count > limits->image_max) return VIBER_ERR_TOO_MANY_IMAGES;
    if (draft->media_format != 0 && (draft->media_format & limits->media_formats) == 0) {
        return VIBER_ERR_BAD_MEDIA_FORMAT;
    }
    if (draft->image_size_bytes > 0 && limits->image_max_bytes > 0 &&
        draft->image_size_bytes > limits->image_max_bytes) {
        return VIBER_ERR_IMAGE_TOO_LARGE;
    }
    if (draft->media_bytes > limits->media_url_max_bytes) return VIBER_ERR_MEDIA_URL_TOO_LONG;
    if (!viber_request_valid_media_url(media, limits->media_url_max_bytes)) return VIBER_ERR_BAD_MEDIA_URL;
    *out_media = media;
    return VIBER_ERR_NONE;
}

static uint32_t check_text_chars(const viber_draft *draft, const viber_limits *limits, bool has_media,
                                 core_str_t *out_text) {
    core_str_t text = {draft->text, draft->text_bytes};
    uint32_t chars = 0;
    uint32_t limit = has_media ? limits->caption_max_chars : limits->text_max_chars;
    if (!has_media && draft->text_bytes == 0) return VIBER_ERR_EMPTY_TEXT;
    if (!viber_request_count_chars(text, &chars)) return VIBER_ERR_BAD_UTF8;
    if (limits->text_unlimited == 0 && chars > limit) {
        return has_media ? VIBER_ERR_CAPTION_TOO_LONG : VIBER_ERR_TEXT_TOO_LONG;
    }
    *out_text = text;
    return VIBER_ERR_NONE;
}

static uint32_t check_draft_content(const viber_draft *draft, viber_request_work *work) {
    uint32_t err;
    if (draft->text_bytes > EDITORIAL_TEXT_MAX) return VIBER_ERR_TEXT_TOO_LONG;
    if (draft->media_bytes > VIBER_MEDIA_URL_MAX) return VIBER_ERR_MEDIA_URL_TOO_LONG;
    work->plan.has_media = (draft->image_count > 0 || draft->media_bytes > 0);
    if (work->plan.has_media) {
        err = check_media_fields(draft, &work->limits, &work->plan.media);
        if (err != VIBER_ERR_NONE) return err;
    }
    return check_text_chars(draft, &work->limits, work->plan.has_media, &work->plan.text);
}

static uint32_t check_service_and_op(const viber_config *config, const outcall_go *event) {
    if (event->service != VIBER_SERVICE) return VIBER_ERR_BAD_SERVICE;
    if (config->has_desc != 0 && config->desc.service != 0 && config->desc.service != VIBER_SERVICE) {
        return VIBER_ERR_BAD_SERVICE;
    }
    return check_operation(event->operation);
}

uint32_t viber_request_check_go(const viber_config *config, const viber_draft *draft, const outcall_go *event,
                                viber_request_work *work) {
    channels_call_arg arg;
    uint32_t err;
    if (config == NULL || draft == NULL) return VIBER_ERR_NO_CONFIG;
    err = check_service_and_op(config, event);
    if (err != VIBER_ERR_NONE) return err;
    memcpy(&arg, event->arg, sizeof arg);
    if (memcmp(draft->pub_id, arg.pub_id, CHANNELS_ID_BYTES) != 0 || draft->revision != arg.revision) {
        return VIBER_ERR_MISMATCHED_DRAFT;
    }
    viber_request_limits_of(config->has_desc != 0 ? &config->desc : NULL, &work->limits);
    err = resolve_member(config, &arg, work);
    if (err != VIBER_ERR_NONE) return err;
    return check_draft_content(draft, work);
}
