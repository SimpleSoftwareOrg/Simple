#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_POSTING_CONTENT_SHAPE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_POSTING_CONTENT_SHAPE_H

#include "lib/fmt/post/post.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posting_content_shape_req {
    char *text_buf;
    size_t text_cap;
    char *title_buf;
    size_t title_cap;
    post_image_choice *images;
    size_t images_cap;
    post_ticket_row *ticket_work;
    size_t ticket_work_cap;
    post_image_row *image_work;
    size_t image_work_cap;
    post_event *event_work;
    post_limits *limits_work;
    uint8_t show_prices;
    uint8_t require_variant;
    uint8_t reserved[6];
} posting_content_shape_req;

typedef struct posting_content_shape_out {
    post_text_result text_result;
    post_text_result title_result;
    post_image_result image_result;
    uint8_t has_text;
    uint8_t has_title;
    uint8_t has_images;
    uint8_t reserved[5];
} posting_content_shape_out;

__attribute__((warn_unused_result)) bool posting_content_shape(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                               const posting_content_shape_req *req, posting_content_shape_out *out);

#endif
