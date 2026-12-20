#include "lib/fmt/post/src/post_internal.h"

#include <string.h>

static post_image_result post_image_error(post_status status) {
    post_image_result result;
    memset(&result, 0, sizeof result);
    result.status = status;
    return result;
}

static bool post_row_matches_variant(const post_image_row *row, core_str_t variant) {
    return row->variant_len == variant.len && memcmp(row->variant, variant.ptr, variant.len) == 0;
}

static uint8_t post_find_next_match(const post_event *event, core_str_t variant, const uint8_t *picked) {
    uint8_t best = POST_IMAGES_MAX;
    uint8_t index;
    for (index = 0; index < event->image_count; index++) {
        if (picked[index] != 0u || !post_row_matches_variant(&event->images[index], variant)) {
            continue;
        }
        if (best == POST_IMAGES_MAX || event->images[index].order < event->images[best].order) {
            best = index;
        }
    }
    return best;
}

static void post_copy_choice(post_image_choice *dest, const post_image_row *src, uint8_t source_index) {
    memset(dest, 0, sizeof *dest);
    dest->order = src->order;
    dest->variant_len = src->variant_len;
    dest->source_index = source_index;
    dest->url_len = src->url_len;
    memcpy(dest->variant, src->variant, src->variant_len);
    memcpy(dest->url, src->url, src->url_len);
}

static uint8_t post_select_images(const post_event *event, const post_limits *limits, post_image_choice *out) {
    uint8_t picked[POST_IMAGES_MAX];
    uint8_t chosen = 0;
    size_t pref;
    memset(picked, 0, sizeof picked);
    for (pref = 0; pref < limits->accepted_count && chosen < limits->image_max; pref++) {
        while (chosen < limits->image_max) {
            uint8_t match = post_find_next_match(event, limits->accepted_variants[pref], picked);
            if (match == POST_IMAGES_MAX) {
                break;
            }
            post_copy_choice(&out[chosen], &event->images[match], match);
            picked[match] = 1u;
            chosen += 1u;
        }
    }
    return chosen;
}

static void post_finish_image_result(post_image_result *result, const post_event *event, const post_limits *limits) {
    bool missing = (limits->require_variant != 0u && result->count == 0u) || result->count < limits->image_min;
    result->cut_fields_used = (event->cut_mask & POST_CUT_IMAGES) != 0u ? POST_CUT_IMAGES : 0u;
    result->missing_variant = missing ? 1u : 0u;
    if (result->cut_fields_used != 0u) {
        result->status = POST_UNAPPROVABLE;
        result->reason = POST_REASON_CUT_FIELD;
        result->approvable = 0;
        return;
    }
    if (missing) {
        result->status = POST_UNAPPROVABLE;
        result->reason = POST_REASON_MISSING_VARIANT;
        result->approvable = 0;
        return;
    }
    result->status = POST_OK;
    result->reason = POST_REASON_NONE;
    result->approvable = 1;
}

post_image_result post_pick_images(const post_event *event, const post_limits *limits, post_image_choice *out,
                                   size_t cap) {
    post_status status;
    post_image_result result;
    if (out == NULL && cap > 0) {
        return post_image_error(POST_ERR_ARG);
    }
    status = post_validate_image_limits(limits, cap);
    if (status == POST_OK) {
        status = post_validate_event(event);
    }
    if (status != POST_OK) {
        return post_image_error(status);
    }
    memset(&result, 0, sizeof result);
    result.count = post_select_images(event, limits, out);
    post_finish_image_result(&result, event, limits);
    return result;
}
