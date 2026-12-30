#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

enum { FIELDS_TITLE_AND_BODY = 2, CHECKS_WITH_IMAGES = MANUAL_CHECK_MAX, CHECKS_WITHOUT_IMAGES = MANUAL_CHECK_MAX - 1 };

typedef struct manual_pack_ctx {
    const manual_state *state;
    const manual_pack_req *request;
    manual_pack_buf *buf;
    manual_pack_view *pack_view;
} manual_pack_ctx;

static bool fail_pack(manual_pack_view *pack_view, uint8_t refused_reason, uint32_t err_status) {
    pack_view->refused_reason = refused_reason;
    pack_view->post_status = manual_u8_of_u32(err_status);
    return false;
}

static uint8_t check_pack_desc(const manual_open_pack *pack, const manual_pack_req *request) {
    const editorial_channel_desc *desc = request->desc;
    if (desc->channel == 0 || desc->channel > ASSIST_CHANNELS_MAX || desc->channel != pack->channel) {
        return ASSIST_REJECTED_BAD_CHANNEL;
    }
    if (desc->mode != EDITORIAL_MODE_MANUAL) return ASSIST_REJECTED_BAD_MODE;
    if (desc->enabled != 1u) return ASSIST_REJECTED_BAD_STATE;
    return 0;
}

static uint8_t desc_image_max(const editorial_channel_desc *desc) {
    if ((desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) != 0u) return POST_IMAGES_MAX;
    return desc->image_max > POST_IMAGES_MAX ? POST_IMAGES_MAX : desc->image_max;
}

static bool build_limits(const manual_pack_req *request, post_limits *limits) {
    const editorial_channel_desc *desc = request->desc;
    if (request->accepted_count > POST_ACCEPTED_VARIANTS_MAX) return false;
    if (request->accepted_count > 0 && request->accepted_variants == NULL) return false;
    memset(limits, 0, sizeof *limits);
    limits->language = request->language;
    limits->show_prices = request->show_prices;
    limits->title_max_bytes = desc->title_max_chars;
    limits->require_variant = request->require_variant;
    limits->accepted_count = request->accepted_count;
    limits->image_max = desc_image_max(desc);
    limits->image_min = desc->image_min;
    for (uint8_t index = 0; index < request->accepted_count; index++) {
        limits->accepted_variants[index] = request->accepted_variants[index];
    }
    return true;
}

static uint32_t desc_text_limit(const editorial_channel_desc *desc, bool has_media) {
    uint32_t chosen;
    if ((desc->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0u) return POST_TEXT_OUTPUT_MAX;
    chosen = has_media && desc->caption_max_chars > 0 ? desc->caption_max_chars : desc->text_max_chars;
    if (chosen == 0 || chosen > POST_TEXT_OUTPUT_MAX) return POST_TEXT_OUTPUT_MAX;
    return chosen;
}

static void merge_text_flags(manual_pack_view *pack_view, const post_text_result *result) {
    pack_view->cut_fields_used |= result->cut_fields_used;
    pack_view->dropped_parts |= result->dropped_parts;
    if (result->truncated != 0u) pack_view->truncated = 1u;
    if (result->approvable == 0u) pack_view->approvable = 0u;
    if (result->status == POST_UNAPPROVABLE) {
        pack_view->post_status = POST_UNAPPROVABLE;
        if (pack_view->post_reason == POST_REASON_NONE) pack_view->post_reason = manual_u8_of_u32(result->reason);
    }
}

static void store_one_image(const post_image_choice *choice, size_t offset, manual_pack_image *dest,
                            char *url_buf) {
    memset(dest, 0, sizeof *dest);
    dest->order = choice->order;
    dest->variant_len = choice->variant_len;
    dest->url_offset = manual_u32_of_size(offset);
    dest->url_len = choice->url_len;
    memcpy(dest->variant, choice->variant, choice->variant_len);
    memcpy(url_buf + offset, choice->url, choice->url_len);
}

static bool copy_one_picked(const manual_pack_ctx *ctx, const post_image_choice *choice, uint8_t index,
                            size_t *offset) {
    if (!manual_url_matches_base(ctx->state, choice->url, choice->url_len)) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_IMAGE);
    }
    if (choice->url_len > ctx->buf->url_cap - *offset) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE);
    }
    store_one_image(choice, *offset, &ctx->buf->images[index], ctx->buf->url_buf);
    *offset += choice->url_len;
    return true;
}

static bool copy_picked_images(const manual_pack_ctx *ctx, uint8_t count) {
    size_t offset = 0;
    if (count == 0) return true;
    if (ctx->state->image_base_bytes == 0) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_IMAGE);
    }
    if (ctx->buf->images == NULL || ctx->buf->images_cap < count || ctx->buf->url_buf == NULL) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE);
    }
    for (uint8_t index = 0; index < count; index++) {
        if (!copy_one_picked(ctx, &ctx->buf->picked[index], index, &offset)) return false;
    }
    ctx->pack_view->url_bytes_used = offset;
    return true;
}

static bool format_pack_images(const manual_pack_ctx *ctx, const post_limits *limits) {
    post_image_result image_res = post_pick_images(ctx->request->event, limits, ctx->buf->picked,
                                                   ctx->buf->picked_cap);
    if (image_res.status != POST_OK && image_res.status != POST_UNAPPROVABLE) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, image_res.status);
    }
    ctx->pack_view->image_count = image_res.count;
    ctx->pack_view->cut_fields_used = image_res.cut_fields_used;
    ctx->pack_view->missing_variant = image_res.missing_variant;
    ctx->pack_view->approvable = image_res.approvable;
    if (image_res.status == POST_UNAPPROVABLE) {
        ctx->pack_view->post_status = POST_UNAPPROVABLE;
        ctx->pack_view->post_reason = manual_u8_of_u32(image_res.reason);
    }
    return copy_picked_images(ctx, image_res.count);
}

static bool format_title_part(const manual_pack_ctx *ctx, const post_limits *limits) {
    post_text_result title_res = post_format_title(ctx->request->event, limits, ctx->buf->text_buf,
                                                   ctx->buf->text_cap);
    if (title_res.status != POST_OK && title_res.status != POST_UNAPPROVABLE) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, title_res.status);
    }
    ctx->pack_view->title.offset = 0;
    ctx->pack_view->title.length = title_res.length;
    ctx->pack_view->field_count = FIELDS_TITLE_AND_BODY;
    merge_text_flags(ctx->pack_view, &title_res);
    return true;
}

static bool format_pack_fields(const manual_pack_ctx *ctx, post_limits *limits) {
    size_t body_offset = 0;
    post_text_result body_res;
    if (ctx->buf->text_buf == NULL) return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE);
    limits->text_max_bytes = desc_text_limit(ctx->request->desc, ctx->pack_view->image_count > 0);
    if (limits->title_max_bytes > 0) {
        if (!format_title_part(ctx, limits)) return false;
        body_offset = ctx->pack_view->title.length;
    } else ctx->pack_view->field_count = 1;
    body_res = post_format_text(ctx->request->event, limits, ctx->buf->text_buf + body_offset,
                                ctx->buf->text_cap - body_offset);
    if (body_res.status != POST_OK && body_res.status != POST_UNAPPROVABLE) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, body_res.status);
    }
    ctx->pack_view->body.offset = body_offset;
    ctx->pack_view->body.length = body_res.length;
    merge_text_flags(ctx->pack_view, &body_res);
    return true;
}

static bool fill_checklist(manual_pack_buf *buf, manual_pack_view *pack_view) {
    uint8_t needed = pack_view->image_count > 0 ? CHECKS_WITH_IMAGES : CHECKS_WITHOUT_IMAGES;
    uint8_t cursor = 0;
    if (buf->checklist == NULL || buf->checklist_cap < needed) {
        return fail_pack(pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE);
    }
    buf->checklist[cursor] = MANUAL_CHECK_TEXT_PASTED;
    cursor += 1;
    if (pack_view->image_count > 0) {
        buf->checklist[cursor] = MANUAL_CHECK_IMAGES_IN_ORDER;
        cursor += 1;
    }
    buf->checklist[cursor] = MANUAL_CHECK_DATE_TIME_SET;
    cursor += 1;
    buf->checklist[cursor] = MANUAL_CHECK_LINK_CHECKED;
    cursor += 1;
    pack_view->checklist_count = cursor;
    return true;
}

static void init_pack_view(const manual_open_pack *pack, manual_pack_view *pack_view) {
    memset(pack_view, 0, sizeof *pack_view);
    memcpy(pack_view->pub_id, pack->pub_id, ASSIST_ID_BYTES);
    memcpy(pack_view->post_id, pack->post_id, ASSIST_ID_BYTES);
    pack_view->revision = pack->revision;
    pack_view->channel = pack->channel;
    pack_view->approvable = 1;
    memcpy(pack_view->approval_hash, pack->approval_hash, ASSIST_HASH_BYTES);
}

static bool build_pack(const manual_pack_ctx *ctx, const manual_open_pack *pack) {
    post_limits limits;
    uint8_t desc_err = check_pack_desc(pack, ctx->request);
    init_pack_view(pack, ctx->pack_view);
    if (desc_err != 0) return fail_pack(ctx->pack_view, desc_err, POST_OK);
    if (!build_limits(ctx->request, &limits)) {
        return fail_pack(ctx->pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_BOUND);
    }
    if (!format_pack_images(ctx, &limits)) return false;
    if (!format_pack_fields(ctx, &limits)) return false;
    return fill_checklist(ctx->buf, ctx->pack_view);
}

static bool validate_pack_inputs(const manual_state *state, const manual_pack_req *request,
                                 const manual_pack_buf *buf) {
    return state != NULL && request != NULL && buf != NULL && request->event != NULL && request->desc != NULL;
}

bool manual_pack(const manual_state *state, const manual_pack_req *request, manual_pack_buf *buf,
                 manual_pack_view *pack_view) {
    manual_pack_ctx ctx = {.state = state, .request = request, .buf = buf, .pack_view = pack_view};
    uint32_t slot;
    if (pack_view == NULL) return false;
    memset(pack_view, 0, sizeof *pack_view);
    if (!validate_pack_inputs(state, request, buf)) {
        return fail_pack(pack_view, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG);
    }
    slot = manual_find_open_by_pub(state, request->pub_id);
    if (slot == MANUAL_NO_SLOT) return fail_pack(pack_view, ASSIST_REJECTED_NOT_FOUND, POST_OK);
    return build_pack(&ctx, &state->open_packs[slot]);
}
