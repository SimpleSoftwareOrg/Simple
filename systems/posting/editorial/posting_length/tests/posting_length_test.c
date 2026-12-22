#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

_Static_assert(POSTING_LENGTH_SERVICE_TELEGRAM == CHANNELS_SERVICE_BOT, "the channel that counts UTF-16 units");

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

CTEST_SUITE("posting_length",
            {"counts_as_the_channel_does", t_posting_length_counts_as_the_channel_does},
            {"refuses_broken_input", t_posting_length_refuses_broken_input},
            {"takes_the_caption_limit_with_a_picture", t_posting_length_takes_the_caption_limit_with_a_picture},
            {"without_a_caption_limit_uses_the_text_limit",
             t_posting_length_without_a_caption_limit_uses_the_text_limit})
