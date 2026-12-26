#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/facebook_request.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"
#include "systems/posting/channels/instagram/instagram.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"
#include "systems/posting/channels/viber/viber_request.h"
#include "systems/posting/editorial/goes_out/goes_out.h"

enum { LENGTH_TEXT_MOST = 8192, LENGTH_SAID = 10, LENGTH_SAID_PICTURE = 20, LENGTH_WIDE = 4 };

typedef bool (*length_takes)(const editorial_channel_desc *desc, core_str_t text, bool has_picture);

typedef struct length_service {
    length_takes takes;
    uint8_t service;
    uint8_t reserved[7];
} length_service;

static char length_ascii[LENGTH_TEXT_MOST];
static char length_wide[LENGTH_TEXT_MOST];
static char length_room[LENGTH_TEXT_MOST];
static unsigned char length_arena[TELEGRAM_REQ_ARENA_BYTES];
static unsigned char length_tail[TELEGRAM_REQ_TAIL_BYTES];
static telegram_req_work length_work;
static telegram_req_out length_out;
static posting_content_view length_view;

static bool telegram_takes(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    const outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    const ev_head head = {.seq = 1u, .time_us = (int64_t)TG_BENCH_BASE_TIME_S * 1000000};
    const telegram_req_call call = {.head = &head, .event = &event};
    tg_bench_default_content(&length_view, length_room);
    if (has_picture) tg_bench_set_photo(&length_view, tg_fx_photo_url);
    length_view.has_desc = 1u;
    length_view.desc = *desc;
    length_view.text = text;
    telegram_req_work_bind(&length_work, length_arena, sizeof length_arena);
    length_out = (telegram_req_out){.tail = length_tail, .tail_cap = sizeof length_tail};
    return telegram_request_build(&length_view, &call, &length_work, &length_out) == CHANNELS_REFUSE_NONE;
}

static bool viber_takes(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    viber_limits limits;
    uint32_t chars = 0;
    viber_request_limits_of(desc, &limits);
    if (!viber_request_count_chars(text, &chars)) return false;
    return limits.text_unlimited != 0 || chars <= (has_picture ? limits.caption_max_chars : limits.text_max_chars);
}

static bool google_takes(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    gbp_post_input input = gbp_bench_post();
    (void)desc;
    (void)has_picture;
    input.summary = text;
    return gbp_request_check_post(&input, false) != GBP_REQ_TEXT_LIMIT;
}

static bool facebook_takes(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    return facebook_request_check_text(text, desc, has_picture) == FACEBOOK_BUILD_OK;
}

static bool instagram_takes(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    const instagram_limits limits = instagram_limits_from_desc(desc);
    (void)has_picture;
    return instagram_check_caption(text, &limits) != INSTAGRAM_REFUSE_CAPTION_TOO_LONG;
}

static const length_service length_services[] = {{telegram_takes, CHANNELS_SERVICE_BOT, {0}},
                                                 {viber_takes, CHANNELS_SERVICE_BROADCAST, {0}},
                                                 {google_takes, CHANNELS_SERVICE_BUSINESS, {0}},
                                                 {facebook_takes, CHANNELS_SERVICE_SOCIAL_FEED, {0}},
                                                 {instagram_takes, CHANNELS_SERVICE_PHOTO_NET, {0}}};

static uint32_t length_differs(const length_service *row, const editorial_channel_desc *desc, core_str_t text) {
    uint32_t differ = 0;
    for (uint32_t picture = 0; picture < 2u; picture++) {
        if (row->takes(desc, text, picture != 0u) != goes_out_text_fits(desc, text, picture != 0u)) differ++;
    }
    return differ;
}

static void length_fill(void) {
    static const char sign[LENGTH_WIDE] = {(char)0xF0u, (char)0x9Fu, (char)0x8Eu, (char)0xB5u};
    memset(length_ascii, 'a', sizeof length_ascii);
    for (uint32_t start = 0; start < LENGTH_TEXT_MOST; start += LENGTH_WIDE) memcpy(length_wide + start, sign, sizeof sign);
}

static uint32_t length_all(const length_service *row, editorial_channel_desc desc) {
    static const uint32_t limits[] = {LENGTH_SAID, LENGTH_SAID_PICTURE, 768, 1024, 1500, 2200, 4096, 7000, LENGTH_TEXT_MOST - 1};
    uint32_t differ = 0;
    desc.service = row->service;
    for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        for (uint32_t signs = limits[index]; signs <= limits[index] + 1u; signs++) {
            differ += length_differs(row, &desc, (core_str_t){length_ascii, signs});
            if (signs * LENGTH_WIDE <= LENGTH_TEXT_MOST) differ += length_differs(row, &desc, (core_str_t){length_wide, (size_t)signs * LENGTH_WIDE});
            if (signs * LENGTH_WIDE <= LENGTH_TEXT_MOST * 2u) {
                differ += length_differs(row, &desc, (core_str_t){length_wide, (size_t)(signs / 2u) * LENGTH_WIDE});
            }
        }
    }
    return differ;
}

static void t_the_page_counts_a_text_as_each_builder_does(ctest_t *test) {
    static const editorial_channel_desc descs[] = {{.text_max_chars = 0u},
                                                   {.text_max_chars = LENGTH_SAID},
                                                   {.caption_max_chars = LENGTH_SAID_PICTURE},
                                                   {.text_max_chars = LENGTH_SAID, .caption_max_chars = LENGTH_SAID_PICTURE},
                                                   {.text_max_chars = LENGTH_TEXT_MOST, .caption_max_chars = LENGTH_TEXT_MOST},
                                                   {.flags = EDITORIAL_CHAN_TEXT_UNLIMITED}};
    length_fill();
    for (uint32_t row = 0; row < sizeof length_services / sizeof length_services[0]; row++) {
        for (uint32_t desc = 0; desc < sizeof descs / sizeof descs[0]; desc++) {
            CHECK_EQ_U64(test, length_all(&length_services[row], descs[desc]), 0u);
        }
    }
}

CTEST_SUITE("posting_builders_length", {"the_page_counts_a_text_as_each_builder_does", t_the_page_counts_a_text_as_each_builder_does})
