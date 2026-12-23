#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { COMPLETE_START = 1800007200, COMPLETE_PHOTO_NET = 5 };

static posting_content_state complete_state;
static posting_content_approval complete_found;
static const uint8_t complete_event[CALENDAR_ID_BYTES] = {7};

static void complete_row(posting_pictures_image *row, const char *name, const char *url) {
    size_t name_len = strlen(name);
    size_t url_len = strlen(url);
    *row = (posting_pictures_image){0};
    memcpy(&row->var_len, &name_len, sizeof row->var_len);
    memcpy(&row->url_len, &url_len, sizeof row->url_len);
    memcpy(row->variant, name, name_len);
    memcpy(row->url, url, url_len);
}

static void complete_setup(ctest_t *test, uint8_t pictures) {
    static const char base[] = "https://media.example.test/";
    editorial_post_drafted fact = {.event_start_utc = COMPLETE_START, .revision = 1, .text_bytes = 4, .channel = 1,
                                   .brand = 1, .image_count = pictures, .lang = {'e', 'n'}};
    memset(&complete_state, 0, sizeof complete_state);
    memcpy(fact.event_id, complete_event, sizeof fact.event_id);
    fact.post_id[0] = 9;
    memcpy(fact.images, "poster", 6);
    memcpy(fact.images + EDITORIAL_IMAGE_NAME_BYTES, "wide", 4);
    CHECK(test, posting_content_kit_event(&complete_state, complete_event, COMPLETE_START));
    complete_row(&complete_state.events[0].images[0], "poster", "https://media.example.test/poster.jpg");
    complete_row(&complete_state.events[0].images[1], "wide", "https://other.example.test/wide.jpg");
    complete_state.events[0].has_images = 1;
    complete_state.events[0].images_count = 2;
    complete_state.has_image_base = 1;
    complete_state.image_base_bytes = sizeof base - 1u;
    memcpy(complete_state.image_base, base, sizeof base - 1u);
    CHECK(test, posting_content_kit_post(&complete_state, &fact, "Text"));
}

static uint8_t complete_why(ctest_t *test, uint8_t service, uint8_t set_max) {
    complete_state.channels[0].has_desc = 1;
    complete_state.channels[0].desc = (editorial_channel_desc){.channel = 1, .service = service, .image_max = set_max};
    CHECK(test, posting_content_approval_of(&complete_state, complete_state.posts[0].post_id, &complete_found));
    return complete_found.pictures_why;
}

static void t_a_whole_post_has_no_picture_cause(ctest_t *test) {
    complete_setup(test, 1);
    CHECK_EQ_U64(test, complete_why(test, 1, 1), 0);
    CHECK_EQ_U64(test, complete_found.picture_count, 1);
    CHECK_EQ_U64(test, complete_found.picture_max, 1);
    complete_setup(test, 0);
    CHECK_EQ_U64(test, complete_why(test, 1, 1), 0);
}

static void t_a_picture_without_a_usable_address_is_a_cause(ctest_t *test) {
    complete_setup(test, 2);
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 0), 12);
    complete_row(&complete_state.events[0].images[1], "wide", "https://media.example.test/wide.jpg");
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 0), 0);
    complete_state.has_image_base = 0;
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 0), 12);
    complete_state.has_image_base = 1;
    complete_state.events[0].has_images = 0;
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 0), 12);
}

static void t_more_pictures_than_the_channel_sends_are_a_cause(ctest_t *test) {
    complete_setup(test, 2);
    CHECK_EQ_U64(test, complete_why(test, 1, 4), 13);
    CHECK_EQ_U64(test, complete_found.picture_count, 2);
    CHECK_EQ_U64(test, complete_found.picture_max, 1);
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 1), 13);
    complete_state.places.channel_story[0] = 2;
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 0), 13);
}

static void t_an_unlimited_channel_keeps_only_the_limit_of_its_service(ctest_t *test) {
    complete_setup(test, 2);
    CHECK_EQ_U64(test, complete_why(test, COMPLETE_PHOTO_NET, 1), 13);
    complete_state.channels[0].desc.flags = EDITORIAL_CHAN_IMAGE_UNLIMITED;
    CHECK(test, posting_content_approval_of(&complete_state, complete_state.posts[0].post_id, &complete_found));
    CHECK_EQ_U64(test, complete_found.picture_max, 10);
}

CTEST_SUITE("posting_content_complete",
            {"a_whole_post_has_no_picture_cause", t_a_whole_post_has_no_picture_cause},
            {"a_picture_without_a_usable_address_is_a_cause", t_a_picture_without_a_usable_address_is_a_cause},
            {"more_pictures_than_the_channel_sends_are_a_cause", t_more_pictures_than_the_channel_sends_are_a_cause},
            {"an_unlimited_channel_keeps_only_the_limit_of_its_service",
             t_an_unlimited_channel_keeps_only_the_limit_of_its_service})
