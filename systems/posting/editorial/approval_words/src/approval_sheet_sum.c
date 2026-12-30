#include "systems/posting/editorial/approval_words/src/approval_sheet_sum.h"

#include <string.h>

#include "systems/posting/shared/posting_pictures/posting_pictures.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum { SHEET_FACTS = 8 };

void approval_sheet_add(approval_sheet_sum *sum, const void *bytes, size_t len) {
    if (!sha256_of(bytes, len, sum->bytes + SHA256_BYTES)) sum->is_whole = false;
    if (sum->is_whole) sum->is_whole = sha256_of(sum->bytes, sizeof sum->bytes, sum->bytes);
}

static const posting_content_post *sheet_post(const approval_words_post *post) {
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *held = &post->content->posts[index];
        if (held->used != 0 && memcmp(held->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return held;
    }
    return NULL;
}

void approval_sheet_add_pictures(approval_sheet_sum *sum, const approval_words_post *post) {
    const posting_content_post *held = sheet_post(post);
    core_str_t stored[POSTING_PICTURES_PER_POST];
    if (held == NULL) return;
    posting_pictures_addresses(posting_content_pictures_of(post->content, held->event_id), held->images, held->image_count, stored);
    for (size_t index = 0; index < POSTING_PICTURES_PER_POST; index++) {
        posting_content_picture picture = {.event_id = held->event_id, .stored = stored[index], .channel = held->channel};
        posting_route_address address;
        const bool goes_out = posting_content_picture_out(post->content, &picture, &address);
        approval_sheet_add(sum, address.text, goes_out ? address.len : 0u);
    }
}

bool approval_sheet_place(const approval_words_post *post, const posting_content_approval *found, uint8_t out[APPROVAL_SHEET_SUM]) {
    const posting_route_applied *route = &found->route;
    const bool is_known = post->channel >= 1u && post->channel <= EDITORIAL_CHANNELS_MAX;
    approval_sheet_sum sum = {.bytes = "posting.sheet.place", .is_whole = true};
    uint8_t facts[SHEET_FACTS] = {0, route->is_test, route->is_story, route->has_place, route->has_own, route->brand_has_place,
                                  route->lang_has_place, found->subject.brand};
    if (is_known) facts[0] = post->content->channels[post->channel - 1u].desc.service;
    approval_sheet_add(&sum, facts, sizeof facts);
    approval_sheet_add(&sum, route->place, sizeof route->place);
    memcpy(out, sum.bytes, APPROVAL_SHEET_SUM);
    return sum.is_whole;
}
