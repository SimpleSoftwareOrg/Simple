#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

_Static_assert(POSTING_LENGTH_SERVICE_TELEGRAM == CHANNELS_SERVICE_BOT, "the channel that counts UTF-16 units");

static posting_content_state length_content;
static const char MIXED[] = "a\xD0\x96\xE2\x82\xAC\xF0\x9F\x8E\x89";

static void t_posting_length_counts_as_the_channel_does(ctest_t *test) {
    uint64_t units = 99;
    CHECK(test, posting_length_units(CHANNELS_SERVICE_BOT, core_str_from_cstr(""), &units));
    CHECK_EQ_U64(test, units, 0);
    CHECK(test, posting_length_units(CHANNELS_SERVICE_BOT, core_str_from_cstr(MIXED), &units));
    CHECK_EQ_U64(test, units, 5);
    CHECK(test, posting_length_units(CHANNELS_SERVICE_BROADCAST, core_str_from_cstr(MIXED), &units));
    CHECK_EQ_U64(test, units, 4);
}

static void t_posting_length_refuses_broken_input(ctest_t *test) {
    uint64_t units = 0;
    CHECK(test, !posting_length_units(1, core_str_from_cstr("a\xFF"), &units));
    CHECK(test, !posting_length_units(1, core_str_from_cstr("\xF0\x9F\x8E"), &units));
    CHECK(test, !posting_length_units(1, (core_str_t){.ptr = NULL, .len = 1}, &units));
    CHECK(test, !posting_length_units(1, core_str_from_cstr("a"), NULL));
}

static void t_posting_length_takes_the_caption_limit_with_a_picture(ctest_t *test) {
    editorial_channel_desc desc = {.text_max_chars = 6, .caption_max_chars = 3, .service = 2};
    posting_length size;
    CHECK(test, posting_length_fits(&desc, core_str_from_cstr(MIXED), false, &size));
    CHECK(test, !posting_length_fits(&desc, core_str_from_cstr(MIXED), true, &size));
    CHECK_EQ_U64(test, size.units, 4);
    CHECK_EQ_U64(test, size.limit, 3);
    CHECK_EQ_U64(test, size.bare_limit, 6);
}

static void t_posting_length_without_a_caption_limit_uses_the_text_limit(ctest_t *test) {
    editorial_channel_desc desc = {.text_max_chars = 3, .service = 2};
    posting_length size;
    CHECK(test, !posting_length_fits(&desc, core_str_from_cstr(MIXED), true, &size));
    CHECK_EQ_U64(test, size.limit, 3);
    desc.text_max_chars = 0;
    CHECK(test, posting_length_fits(&desc, core_str_from_cstr(MIXED), true, &size));
}

static bool length_over(uint8_t images, const char *text) {
    static char words[256];
    posting_view_buf buf = {.data = words, .cap = sizeof words};
    editorial_post_drafted draft = {.channel = 1, .image_count = images};
    size_t bytes = strlen(text);
    memcpy(&draft.text_bytes, &bytes, sizeof draft.text_bytes);
    return posting_length_caption_over(&length_content, &draft, text, &buf);
}

static void t_posting_length_of_a_live_post_counts_the_picture_online(ctest_t *test) {
    posting_content_post *post = &length_content.posts[0];
    posting_content_channel *channel = &length_content.channels[0];
    memset(&length_content, 0, sizeof length_content);
    *post = (posting_content_post){.used = 1, .revision = 1, .channel = 1};
    channel->has_desc = 1;
    channel->desc = (editorial_channel_desc){.text_max_chars = 6, .caption_max_chars = 3, .service = 2, .flags = EDITORIAL_CHAN_CAN_EDIT};
    CHECK(test, length_over(1, "four"));
    CHECK(test, !length_over(0, "four"));
    post->is_live = 1;
    CHECK(test, !length_over(1, "four"));
    post->live_picture = 1;
    CHECK(test, length_over(0, "four"));
    CHECK(test, !length_over(0, "one"));
    post->is_live = 0;
    post->live_picture = 0;
    post->older_live = 1;
    CHECK(test, !length_over(1, "four"));
    post->older_live = POSTING_CONTENT_LIVE_LEAVING;
    CHECK(test, length_over(1, "four"));
    channel->desc.flags = 0;
    CHECK(test, !length_over(0, "four"));
}

CTEST_SUITE("posting_length",
            {"counts_as_the_channel_does", t_posting_length_counts_as_the_channel_does},
            {"refuses_broken_input", t_posting_length_refuses_broken_input},
            {"takes_the_caption_limit_with_a_picture", t_posting_length_takes_the_caption_limit_with_a_picture},
            {"without_a_caption_limit_uses_the_text_limit",
             t_posting_length_without_a_caption_limit_uses_the_text_limit},
            {"of_a_live_post_counts_the_picture_online", t_posting_length_of_a_live_post_counts_the_picture_online})
