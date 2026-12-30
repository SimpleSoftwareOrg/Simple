#ifndef LIB_FMT_POST_TESTS_POST_FIXTURE_H
#define LIB_FMT_POST_TESTS_POST_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/post/post.h"

typedef struct post_fx_price {
    int64_t price;
    uint8_t couple;
} post_fx_price;

void post_fx_set_ticket(post_ticket_row *row, post_fx_price spec, const char *name_en,
                        const char *name_bg);

void post_fx_set_image(post_image_row *row, uint16_t order, const char *variant, const char *url);

void post_fx_sample(post_event *event, post_ticket_row tickets[POST_TICKETS_MAX],
                    post_image_row images[POST_IMAGES_MAX]);

void post_fx_longest(post_event *event, post_ticket_row tickets[POST_TICKETS_MAX],
                     post_image_row images[POST_IMAGES_MAX]);

__attribute__((warn_unused_result)) post_limits post_fx_limits(uint8_t language, uint32_t text_max_bytes, uint8_t show_prices);

__attribute__((warn_unused_result)) bool post_fx_valid_utf8(const char *bytes, size_t len);

#endif
