#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_content_shape/posting_content_shape.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static uint8_t language_of(const char lang[EDITORIAL_LANG_BYTES]) {
    if (lang[0] == 'b' && lang[1] == 'g') return POST_LANG_BG;
    return POST_LANG_EN;
}

static uint16_t event_cut_mask(const posting_content_event *event) {
    uint16_t mask = event->cut_fields & CALENDAR_CONTENT_CUT_MASK;
    if (event->tickets_cut != 0) mask |= POST_CUT_TICKETS;
    if (event->images_cut != 0) mask |= POST_CUT_IMAGES;
    return mask;
}

static void fill_event_rows(const posting_content_event *src, const posting_content_shape_req *req,
                            post_event *dest) {
    uint8_t tcount = src->tickets_count <= CALENDAR_TICKETS_MAX ? src->tickets_count : 0;
    uint8_t icount = src->images_count <= CALENDAR_IMAGES_MAX ? src->images_count : 0;
    if (req->ticket_work != NULL && req->ticket_work_cap >= tcount) {
        if (tcount > 0) memcpy(req->ticket_work, src->tickets, (size_t)tcount * sizeof(post_ticket_row));
        dest->tickets = req->ticket_work;
        dest->ticket_count = tcount;
    }
    if (req->image_work != NULL && req->image_work_cap >= icount) {
        if (icount > 0) memcpy(req->image_work, src->images, (size_t)icount * sizeof(post_image_row));
        dest->images = req->image_work;
        dest->image_count = icount;
    }
}

static void fill_post_event(const posting_content_state *state, const posting_content_event *src,
                            const posting_content_shape_req *req, post_event *dest) {
    memset(dest, 0, sizeof *dest);
    if (src->has_name != 0 && src->name_len <= CALENDAR_TEXT_MAX) {
        dest->name = (core_str_t){src->name, src->name_len};
    }
    if (src->has_core != 0) {
        posting_zone_setting zone = pc_zone_setting(state->has_zone != 0 ? &state->zone : NULL);
        if (!posting_zone_local_date(&zone, src->start_utc, &dest->start_local)) dest->start_local = (post_local_date){0};
    }
    dest->djs = (core_str_t){src->djs, src->djs_bytes};
    dest->description_en = (core_str_t){src->description_en, src->description_en_bytes};
    dest->description_bg = (core_str_t){src->description_bg, src->description_bg_bytes};
    dest->short_description_en = (core_str_t){src->short_description_en, src->short_description_en_bytes};
    dest->short_description_bg = (core_str_t){src->short_description_bg, src->short_description_bg_bytes};
    dest->dress_code = (core_str_t){src->dress_code, src->dress_code_bytes};
    dest->dress_code_bg = (core_str_t){src->dress_code_bg, src->dress_code_bg_bytes};
    dest->cut_mask = event_cut_mask(src);
    fill_event_rows(src, req, dest);
}

static uint32_t text_limit_of(const posting_content_channel *chan, bool has_media) {
    uint32_t limit = POST_TEXT_OUTPUT_MAX;
    if (chan->has_desc == 0) return limit;
    if ((chan->desc.flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0) return POST_TEXT_OUTPUT_MAX;
    limit = has_media && chan->desc.caption_max_chars > 0 ? chan->desc.caption_max_chars
                                                          : chan->desc.text_max_chars;
    if (limit == 0 || limit > POST_TEXT_OUTPUT_MAX) return POST_TEXT_OUTPUT_MAX;
    return limit;
}

static void add_variants(const posting_content_post *post, post_limits *limits) {
    for (uint8_t idx = 0; idx < post->image_count && idx < POSTING_CONTENT_IMAGES_MAX; idx++) {
        const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t vlen = 0;
        while (vlen < EDITORIAL_IMAGE_NAME_BYTES && slot[vlen] != 0) vlen++;
        if (vlen == 0) continue;
        limits->accepted_variants[limits->accepted_count] = (core_str_t){slot, vlen};
        limits->accepted_count++;
    }
}

static void fill_limits(const posting_content_post *post, const posting_content_channel *chan,
                        const posting_content_shape_req *req, post_limits *limits) {
    uint8_t img_max = POST_IMAGES_MAX;
    memset(limits, 0, sizeof *limits);
    limits->language = language_of(post->lang);
    limits->show_prices = req->show_prices;
    limits->require_variant = req->require_variant;
    if (chan->has_desc != 0) {
        limits->title_max_bytes = chan->desc.title_max_chars;
        limits->image_min = chan->desc.image_min;
        if ((chan->desc.flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0 && chan->desc.image_max <= POST_IMAGES_MAX) {
            img_max = chan->desc.image_max;
        }
    }
    limits->image_max = img_max;
    limits->text_max_bytes = text_limit_of(chan, post->image_count > 0);
    add_variants(post, limits);
}

static bool shaped_url_fits(const posting_content_state *state, const post_image_choice *image) {
    return posting_pictures_under_base(posting_content_image_base(state), (core_str_t){.ptr = image->url, .len = image->url_len});
}

static void filter_shaped_urls(const posting_content_state *state, post_image_choice *images, uint8_t count) {
    for (uint8_t idx = 0; idx < count; idx++) {
        if (!shaped_url_fits(state, &images[idx])) {
            memset(images[idx].url, 0, sizeof images[idx].url);
            images[idx].url_len = 0;
        }
    }
}

static bool run_shape_calls(const posting_content_state *state, const posting_content_shape_req *req,
                            posting_content_shape_out *dest) {
    post_event *event = req->event_work;
    post_limits *limits = req->limits_work;
    if (req->images != NULL && req->images_cap >= limits->image_max) {
        dest->image_result = post_pick_images(event, limits, req->images, req->images_cap);
        filter_shaped_urls(state, req->images, dest->image_result.count);
        dest->has_images = 1;
    }
    if (req->title_buf != NULL && limits->title_max_bytes > 0) {
        dest->title_result = post_format_title(event, limits, req->title_buf, req->title_cap);
        dest->has_title = 1;
    }
    if (req->text_buf != NULL) {
        dest->text_result = post_format_text(event, limits, req->text_buf, req->text_cap);
        dest->has_text = 1;
    }
    return true;
}

static bool shape_args_valid(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const posting_content_shape_req *req, posting_content_shape_out *dest) {
    if (state == NULL || pub_id == NULL || req == NULL || dest == NULL) return false;
    return req->event_work != NULL && req->limits_work != NULL;
}

bool posting_content_shape(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                           const posting_content_shape_req *req, posting_content_shape_out *dest) {
    uint32_t pub_slot;
    uint32_t post_slot;
    uint32_t event_slot;
    if (!shape_args_valid(state, pub_id, req, dest)) return false;
    memset(dest, 0, sizeof *dest);
    pub_slot = pc_find_pub(state, pub_id);
    if (pub_slot == PC_NO_SLOT) return false;
    post_slot = pc_find_post(state, state->pubs[pub_slot].post_id);
    if (post_slot == PC_NO_SLOT || state->posts[post_slot].revision != state->pubs[pub_slot].revision) return false;
    event_slot = pc_find_event(state, state->posts[post_slot].event_id);
    if (event_slot == PC_NO_SLOT) return false;
    fill_post_event(state, &state->events[event_slot], req, req->event_work);
    fill_limits(&state->posts[post_slot], &state->channels[state->pubs[pub_slot].channel - 1u], req, req->limits_work);
    return run_shape_calls(state, req, dest);
}
