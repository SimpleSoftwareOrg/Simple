#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "posting_content_shape_support.h"

static void t_pcshape_no_images_formats_text_and_title(ctest_t *test) {
    pcshape_test_seed_base();
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 1);
    CHECK_EQ_U64(test, pcshape_test_out.has_title, 1);
    CHECK_EQ_U64(test, pcshape_test_out.has_images, 1);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 0);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.approvable, 1);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    CHECK_EQ_MEM(test, pcshape_test_text, 29, "Night\nThu, 01 Jan 1970, 00:00", 29);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 19);
    CHECK_EQ_MEM(test, pcshape_test_title, 19, "Night - 01 Jan 1970", 19);
}

static void t_pcshape_one_image_matches_variant_and_base_url(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_set_image_base("https://media.example.test");
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 5, "portrait", "https://media.example.test/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 1);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.approvable, 1);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.missing_variant, 0);
    CHECK_EQ_U64(test, pcshape_test_images[0].order, 5);
    CHECK_EQ_U64(test, pcshape_test_images[0].source_index, 0);
    CHECK_EQ_U64(test, pcshape_test_images[0].variant_len, 8);
    CHECK_EQ_MEM(test, pcshape_test_images[0].variant, 8, "portrait", 8);
    CHECK_EQ_U64(test, pcshape_test_images[0].url_len, 32);
    CHECK_EQ_MEM(test, pcshape_test_images[0].url, 32, "https://media.example.test/p.jpg", 32);
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 4);
}

static void t_pcshape_picks_sixteen_rows_by_variant_preference(ctest_t *test) {
    static const char *variants[4] = {"one", "two", "three", "four"};
    pcshape_test_seed_base();
    pcshape_test_set_image_base("https://img.example.test");
    pcshape_test_state.channels[0].desc.image_max = 16;
    for (uint8_t idx = 0; idx < 4; idx++) pcshape_test_add_post_variant(idx, variants[idx]);
    for (uint8_t idx = 0; idx < 16; idx++) {
        pcshape_test_add_image_row(idx, (uint16_t)(16u - idx), variants[idx % 4u],
                                   "https://img.example.test/i.jpg");
    }
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 16);
    CHECK_EQ_MEM(test, pcshape_test_images[0].variant, 3, "one", 3);
    CHECK_EQ_U64(test, pcshape_test_images[0].order, 4);
    CHECK_EQ_U64(test, pcshape_test_images[0].source_index, 12);
    CHECK_EQ_U64(test, pcshape_test_images[1].order, 8);
    CHECK_EQ_U64(test, pcshape_test_images[2].order, 12);
    CHECK_EQ_U64(test, pcshape_test_images[3].order, 16);
    CHECK_EQ_MEM(test, pcshape_test_images[4].variant, 3, "two", 3);
    CHECK_EQ_U64(test, pcshape_test_images[15].source_index, 3);
}

static void t_pcshape_absent_buffers_and_small_caps_skip_results(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_req.text_buf = NULL;
    pcshape_test_req.title_buf = NULL;
    pcshape_test_req.images = NULL;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0);
    CHECK_EQ_U64(test, pcshape_test_out.has_title, 0);
    CHECK_EQ_U64(test, pcshape_test_out.has_images, 0);
    pcshape_test_seed_base();
    pcshape_test_req.images_cap = 3;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_images, 0);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_OK);
}

static void t_pcshape_title_and_text_at_limit_fit(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.title_max_chars = 19;
    pcshape_test_state.channels[0].desc.text_max_chars = 29;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 19);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.truncated, 0);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.dropped_parts, 0);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 0);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.dropped_parts, 0);
}

static void t_pcshape_title_and_text_one_byte_over_drop_date(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.title_max_chars = 18;
    pcshape_test_state.channels[0].desc.text_max_chars = 28;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 5);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.dropped_parts, POST_PART_DATE);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.truncated, 0);
    CHECK_EQ_MEM(test, pcshape_test_title, 5, "Night", 5);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 5);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.dropped_parts, POST_PART_DATE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 0);
    CHECK_EQ_MEM(test, pcshape_test_text, 5, "Night", 5);
}

static void t_pcshape_title_and_text_one_byte_over_cut_name(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_set_name("NightX");
    pcshape_test_state.channels[0].desc.title_max_chars = 5;
    pcshape_test_state.channels[0].desc.text_max_chars = 5;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 5);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.truncated, 1);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.dropped_parts, POST_PART_DATE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 5);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 1);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.dropped_parts, POST_PART_DATE);
    CHECK_EQ_MEM(test, pcshape_test_text, 5, "Night", 5);
}

static void t_pcshape_utf8_cut_keeps_sequence_whole(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_set_name("ab\xF0\x9F\x8E\xB5" "c");
    pcshape_test_state.channels[0].desc.title_max_chars = 5;
    pcshape_test_state.channels[0].desc.text_max_chars = 4;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 2);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.truncated, 1);
    CHECK(test, pcshape_test_valid_utf8(pcshape_test_title, pcshape_test_out.title_result.length));
    CHECK_EQ_MEM(test, pcshape_test_title, 2, "ab", 2);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 2);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 1);
    CHECK(test, pcshape_test_valid_utf8(pcshape_test_text, pcshape_test_out.text_result.length));
    CHECK_EQ_MEM(test, pcshape_test_text, 2, "ab", 2);
}

static void t_pcshape_utf8_cut_includes_whole_sequence_at_boundary(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_set_name("ab\xE2\x82\xAC" "c");
    pcshape_test_state.channels[0].desc.title_max_chars = 5;
    pcshape_test_state.channels[0].desc.text_max_chars = 5;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 5);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 1);
    CHECK(test, pcshape_test_valid_utf8(pcshape_test_text, pcshape_test_out.text_result.length));
    CHECK_EQ_MEM(test, pcshape_test_text, 5, "ab\xE2\x82\xAC", 5);
}

static void t_pcshape_bulgarian_channel_uses_bg_fields_and_labels(ctest_t *test) {
    posting_content_event *event;
    pcshape_test_seed_base();
    event = &pcshape_test_state.events[0];
    pcshape_test_state.posts[0].lang[0] = 'b';
    pcshape_test_state.posts[0].lang[1] = 'g';
    memcpy(event->short_description_en, "en-short", 8);
    event->short_description_en_bytes = 8;
    memcpy(event->short_description_bg, "bg-short", 8);
    event->short_description_bg_bytes = 8;
    memcpy(event->dress_code, "en-dress", 8);
    event->dress_code_bytes = 8;
    memcpy(event->dress_code_bg, "bg-dress", 8);
    event->dress_code_bg_bytes = 8;
    event->cut_fields = CALENDAR_CUT_SHORT_DESCRIPTION_BG | CALENDAR_CUT_DRESS_CODE_BG;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->language, POST_LANG_BG);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.cut_fields_used, POST_CUT_SHORT_BG | POST_CUT_DRESS_BG);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 22);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 71);
    CHECK_EQ_MEM(test, pcshape_test_text, 71,
                 "Night\nЧет, 01 яну 1970, 00:00\n\nbg-short\n\nДрескод: bg-dress", 71);
}

static void t_pcshape_non_bg_language_falls_back_to_english(ctest_t *test) {
    posting_content_event *event;
    pcshape_test_seed_base();
    event = &pcshape_test_state.events[0];
    pcshape_test_state.posts[0].lang[0] = 'd';
    pcshape_test_state.posts[0].lang[1] = 'e';
    memcpy(event->short_description_en, "english", 7);
    event->short_description_en_bytes = 7;
    memcpy(event->short_description_bg, "bulgarian", 9);
    event->short_description_bg_bytes = 9;
    memcpy(event->dress_code, "smart", 5);
    event->dress_code_bytes = 5;
    memcpy(event->dress_code_bg, "elegan", 6);
    event->dress_code_bg_bytes = 6;
    event->cut_fields = CALENDAR_CUT_SHORT_DESCRIPTION_BG | CALENDAR_CUT_DRESS_CODE_BG;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->language, POST_LANG_EN);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 57);
    CHECK_EQ_MEM(test, pcshape_test_text, 57,
                 "Night\nThu, 01 Jan 1970, 00:00\n\nenglish\n\nDress code: smart", 57);
}

static void t_pcshape_zone_offset_moves_local_time_and_date(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.has_zone = 1;
    pcshape_test_state.zone.std_offset_s = 3600;
    pcshape_test_state.zone.dst_offset_s = 3600;
    pcshape_test_state.events[0].start_utc = 82800;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 19);
    CHECK_EQ_MEM(test, pcshape_test_title, 19, "Night - 02 Jan 1970", 19);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    CHECK_EQ_MEM(test, pcshape_test_text, 29, "Night\nFri, 02 Jan 1970, 00:00", 29);
    CHECK_EQ_U64(test, pcshape_test_event.start_local.day, 2);
    CHECK_EQ_U64(test, pcshape_test_event.start_local.hour, 0);
}

static void t_pcshape_channel_without_desc_uses_defaults(ctest_t *test) {
    posting_content_event *event;
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].has_desc = 0;
    event = &pcshape_test_state.events[0];
    memset(event->name, 'A', 56);
    event->name_len = 56;
    memset(event->short_description_en, 's', 512);
    event->short_description_en_bytes = 512;
    memset(event->dress_code, 'd', 256);
    event->dress_code_bytes = 256;
    memset(event->djs, 'j', 64);
    event->djs_bytes = 64;
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "portrait", "https://media.example.test/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_title, 0);
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->title_max_bytes, 0);
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 16);
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 8192);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.dropped_parts, 0);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.truncated, 0);
    CHECK(test, pcshape_test_out.text_result.length > 800);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 1);
}

static void t_pcshape_text_unlimited_flag_uses_8192(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.flags = EDITORIAL_CHAN_TEXT_UNLIMITED;
    pcshape_test_state.channels[0].desc.text_max_chars = 10;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 8192);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
}

static void t_pcshape_text_limits_zero_and_over_max_clamp(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 0;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 8192);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 9000;
    pcshape_test_req.text_cap = 8191;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 8192);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_SPACE);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 9000;
    pcshape_test_req.text_cap = 8192;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
}

static void t_pcshape_caption_limit_applies_only_with_media(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 100;
    pcshape_test_state.channels[0].desc.caption_max_chars = 40;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 100);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 100;
    pcshape_test_state.channels[0].desc.caption_max_chars = 40;
    pcshape_test_add_post_variant(0, "portrait");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 40);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.text_max_chars = 100;
    pcshape_test_state.channels[0].desc.caption_max_chars = 0;
    pcshape_test_add_post_variant(0, "portrait");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->text_max_bytes, 100);
}

static void t_pcshape_image_max_flags_and_clamps(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.flags = EDITORIAL_CHAN_IMAGE_UNLIMITED;
    pcshape_test_state.channels[0].desc.image_max = 2;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 16);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.image_max = 20;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 16);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.image_max = 3;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 3);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.image_max = 0;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->image_max, 0);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 0);
}

static void t_pcshape_title_limit_zero_skips_title(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.title_max_chars = 0;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_req.limits_work->title_max_bytes, 0);
    CHECK_EQ_U64(test, pcshape_test_out.has_title, 0);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 1);
}

static void t_pcshape_title_limit_above_output_max_clamps(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.title_max_chars = 9000;
    pcshape_test_req.title_cap = 8191;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_SPACE);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.title_max_chars = 9000;
    pcshape_test_req.title_cap = 8192;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.length, 19);
}

static void t_pcshape_show_prices_formats_tickets_with_work_rows(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_req.show_prices = 1;
    pcshape_test_add_ticket(0, 1500, 0, "Early");
    pcshape_test_add_ticket(1, 2500, 1, "");
    pcshape_test_add_ticket(2, 0, 0, "List");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 97);
    CHECK_EQ_MEM(test, pcshape_test_text, 97,
                 "Night\nThu, 01 Jan 1970, 00:00\n\nTickets: Early: 15.00 EUR / person; "
                 "25.00 EUR / couple; List: Free", 97);
}

static void t_pcshape_ticket_work_cap_and_show_prices_zero_omit_prices(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_req.show_prices = 1;
    pcshape_test_req.ticket_work_cap = 1;
    pcshape_test_add_ticket(0, 1500, 0, "Early");
    pcshape_test_add_ticket(1, 2500, 1, "Late");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    pcshape_test_seed_base();
    pcshape_test_req.show_prices = 0;
    pcshape_test_add_ticket(0, 1500, 0, "Early");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
    pcshape_test_seed_base();
    pcshape_test_req.show_prices = 1;
    pcshape_test_req.ticket_work = NULL;
    pcshape_test_add_ticket(0, 1500, 0, "Early");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.length, 29);
}

static void t_pcshape_filters_urls_outside_image_base(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_set_image_base("https://media.example.test");
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "portrait", "https://media.example.test/p.jpg");
    pcshape_test_add_image_row(1, 2, "portrait", "https://media.example.testx/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 2);
    CHECK_EQ_U64(test, pcshape_test_images[0].url_len, 32);
    CHECK_EQ_U64(test, pcshape_test_images[1].url_len, 0);
    CHECK_EQ_U64(test, (unsigned char)pcshape_test_images[1].url[0], 0);
}

static void t_pcshape_without_image_base_clears_urls(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "portrait", "https://media.example.test/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 1);
    CHECK_EQ_U64(test, pcshape_test_images[0].url_len, 0);
    CHECK_EQ_U64(test, (unsigned char)pcshape_test_images[0].url[0], 0);
    CHECK_EQ_U64(test, (unsigned char)pcshape_test_images[0].url[255], 0);
}

CTEST_SUITE("posting_content_shape",
            {"no_images_formats_text_and_title", t_pcshape_no_images_formats_text_and_title},
            {"one_image_matches_variant_and_base_url", t_pcshape_one_image_matches_variant_and_base_url},
            {"picks_sixteen_rows_by_variant_preference", t_pcshape_picks_sixteen_rows_by_variant_preference},
            {"absent_buffers_and_small_caps_skip_results", t_pcshape_absent_buffers_and_small_caps_skip_results},
            {"title_and_text_at_limit_fit", t_pcshape_title_and_text_at_limit_fit},
            {"title_and_text_one_byte_over_drop_date", t_pcshape_title_and_text_one_byte_over_drop_date},
            {"title_and_text_one_byte_over_cut_name", t_pcshape_title_and_text_one_byte_over_cut_name},
            {"utf8_cut_keeps_sequence_whole", t_pcshape_utf8_cut_keeps_sequence_whole},
            {"utf8_cut_includes_whole_sequence_at_boundary", t_pcshape_utf8_cut_includes_whole_sequence_at_boundary},
            {"bulgarian_channel_uses_bg_fields_and_labels", t_pcshape_bulgarian_channel_uses_bg_fields_and_labels},
            {"non_bg_language_falls_back_to_english", t_pcshape_non_bg_language_falls_back_to_english},
            {"zone_offset_moves_local_time_and_date", t_pcshape_zone_offset_moves_local_time_and_date},
            {"channel_without_desc_uses_defaults", t_pcshape_channel_without_desc_uses_defaults},
            {"text_unlimited_flag_uses_8192", t_pcshape_text_unlimited_flag_uses_8192},
            {"text_limits_zero_and_over_max_clamp", t_pcshape_text_limits_zero_and_over_max_clamp},
            {"caption_limit_applies_only_with_media", t_pcshape_caption_limit_applies_only_with_media},
            {"image_max_flags_and_clamps", t_pcshape_image_max_flags_and_clamps},
            {"title_limit_zero_skips_title", t_pcshape_title_limit_zero_skips_title},
            {"title_limit_above_output_max_clamps", t_pcshape_title_limit_above_output_max_clamps},
            {"show_prices_formats_tickets_with_work_rows", t_pcshape_show_prices_formats_tickets_with_work_rows},
            {"ticket_work_cap_and_show_prices_zero_omit_prices",
             t_pcshape_ticket_work_cap_and_show_prices_zero_omit_prices},
            {"filters_urls_outside_image_base", t_pcshape_filters_urls_outside_image_base},
            {"without_image_base_clears_urls", t_pcshape_without_image_base_clears_urls})
