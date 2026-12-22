#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_TESTS_POSTING_CONTENT_SHAPE_SUPPORT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_TESTS_POSTING_CONTENT_SHAPE_SUPPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_content_shape/posting_content_shape.h"

enum {
    PCSHAPE_TEST_BUFFER_BYTES = 8192,
    PCSHAPE_TEST_WORK_ROWS = 16,
    PCSHAPE_TEST_IMAGES_CAP = 16
};

extern posting_content_state pcshape_test_state;
extern posting_content_shape_req pcshape_test_req;
extern posting_content_shape_out pcshape_test_out;
extern post_event pcshape_test_event;
extern post_limits pcshape_test_limits;
extern post_ticket_row pcshape_test_ticket_work[PCSHAPE_TEST_WORK_ROWS];
extern post_image_row pcshape_test_image_work[PCSHAPE_TEST_WORK_ROWS];
extern post_image_choice pcshape_test_images[PCSHAPE_TEST_IMAGES_CAP];
extern char pcshape_test_title[PCSHAPE_TEST_BUFFER_BYTES];
extern char pcshape_test_text[PCSHAPE_TEST_BUFFER_BYTES];
extern uint8_t pcshape_test_pub_id[EDITORIAL_ID_BYTES];

void pcshape_test_seed_base(void);
void pcshape_test_set_name(const char *name);
void pcshape_test_add_post_variant(uint8_t index, const char *variant);
void pcshape_test_add_image_row(uint8_t index, uint16_t order, const char *variant, const char *url);
void pcshape_test_add_ticket(uint8_t index, int64_t price, uint8_t per_couple, const char *name);
void pcshape_test_set_image_base(const char *base);
bool pcshape_test_run(void);
void pcshape_test_check_refused_zeroed(ctest_t *test);
bool pcshape_test_valid_utf8(const char *bytes, size_t len);

#endif
