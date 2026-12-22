#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view instagram_audit_module_view;
static posting_content_state instagram_audit_module_content;
static instagram_state instagram_audit_module_state;
static instagram_state instagram_audit_module_before;
static bench_host instagram_audit_module_host;
static char instagram_audit_module_caption[INSTAGRAM_CAPTION_BYTES_MAX];
static const char instagram_audit_module_bad_utf8[1] = {(char)0xD0};
static const uint16_t instagram_audit_module_unsupported[4] = {
    CHANNELS_OP_EDIT, CHANNELS_OP_DELETE, CHANNELS_OP_TOKEN_REFRESH, CHANNELS_OP_NONE
};

static size_t instagram_audit_module_repeat(char *dest, const char *piece, size_t count) {
    size_t piece_len = strlen(piece);
    size_t used = 0;
    for (size_t index = 0; index < count; index++) {
        memcpy(dest + used, piece, piece_len);
        used += piece_len;
    }
    return used;
}

static void instagram_audit_module_set_ref_bytes(outcall_go *event, uint8_t ref_bytes) {
    channels_call_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    arg.ref_bytes = ref_bytes;
    memcpy(event->arg, &arg, sizeof arg);
}

static void instagram_audit_module_guard_check(ctest_t *test) {
    size_t bad = 0;
    for (size_t item_index = 0; item_index < 2; item_index++) {
        size_t start = item_index < instagram_audit_module_host.count
                           ? instagram_audit_module_host.items[item_index].len
                           : 0;
        for (size_t pos = start; pos < sizeof instagram_audit_module_host.items[0].bytes; pos++) {
            if (instagram_audit_module_host.items[item_index].bytes[pos] != 0xA5u) bad++;
        }
    }
    CHECK_EQ_U64(test, bad, 0);
}

static void instagram_audit_module_go(ctest_t *test, const posting_content_state *content,
                                      const outcall_go *event) {
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 77, 1769889600);
    memset(&instagram_audit_module_state, 0, sizeof instagram_audit_module_state);
    instagram_audit_module_state.calls.next_slot = 3u;
    instagram_audit_module_state.calls.rows[0].go_seq = 55u;
    memcpy(&instagram_audit_module_before, &instagram_audit_module_state,
           sizeof instagram_audit_module_before);
    memset(&instagram_audit_module_host, 0, sizeof instagram_audit_module_host);
    memset(instagram_audit_module_host.items, 0xA5, sizeof instagram_audit_module_host.items);
    instagram_audit_module_host.content = content;
    instagram_audit_module_host.calls = &instagram_audit_module_state.calls;
    head.len = sizeof *event;
    CHECK(test, bench_host_run_handler(&instagram_audit_module_host, &instagram_module, &head, event));
    CHECK_EQ_MEM(test, &instagram_audit_module_state, sizeof instagram_audit_module_state,
                 &instagram_audit_module_before, sizeof instagram_audit_module_before);
    instagram_audit_module_guard_check(test);
}

static void instagram_audit_module_expect_result(ctest_t *test, uint8_t expected_outcome,
                                                 uint32_t expected_code, uint64_t expected_go_seq) {
    outcall_result result;
    channels_done_arg done;
    CHECK_EQ_U64(test, instagram_audit_module_host.count, 1);
    CHECK_EQ_U64(test, instagram_audit_module_host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, instagram_audit_module_host.items[0].len, sizeof result);
    memcpy(&result, instagram_audit_module_host.items[0].bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.go_seq, expected_go_seq);
    CHECK_EQ_U64(test, result.outcome, expected_outcome);
    CHECK_EQ_U64(test, result.exchanged, 0);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    CHECK_EQ_U64(test, done.error_code, expected_code);
}

static void instagram_audit_module_refuse(ctest_t *test, const posting_content_state *content,
                                          const outcall_go *event, uint32_t expected_code) {
    instagram_audit_module_go(test, content, event);
    instagram_audit_module_expect_result(test, OUTCALL_OUTCOME_REFUSED, expected_code, 77u);
}

static void instagram_audit_module_load_story(const char *image_url, uint8_t image_count) {
    bench_init_view(&instagram_audit_module_view, image_url, "Story caption");
    if (image_count > 1u) {
        memcpy(&instagram_audit_module_view.images[1], &instagram_audit_module_view.images[0],
               sizeof instagram_audit_module_view.images[0]);
        instagram_audit_module_view.image_count = image_count;
    }
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_content.places.channel_story[instagram_audit_module_view.channel - 1u] = 2u;
}

static void instagram_audit_module_text_only_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, NULL, "Just text");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_non_https_url_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, "http://cdn.example.invalid/a.jpg", "Caption");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_invalid_utf8_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, NULL);
    instagram_audit_module_view.text = (core_str_t){instagram_audit_module_bad_utf8, 1};
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_container_id_over_length_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    instagram_audit_module_set_ref_bytes(&event, 32);
    instagram_audit_module_refuse(test, NULL, &event, 4);
}

static void instagram_audit_module_hashtags_over_default_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    size_t length = instagram_audit_module_repeat(instagram_audit_module_caption, "#a ", 31);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, NULL);
    instagram_audit_module_view.text = (core_str_t){instagram_audit_module_caption, length};
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 3);
}

static void instagram_audit_module_mentions_over_default_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    size_t length = instagram_audit_module_repeat(instagram_audit_module_caption, "@user ", 21);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, NULL);
    instagram_audit_module_view.text = (core_str_t){instagram_audit_module_caption, length};
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 3);
}

static void instagram_audit_module_caption_over_2200_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(instagram_audit_module_caption, 'a', 2201);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, NULL);
    instagram_audit_module_view.text = (core_str_t){instagram_audit_module_caption, 2201};
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 3);
}

static void instagram_audit_module_carousel_one_image_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, "Caption");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_story_publish_step_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_PUBLISH, NULL);
    instagram_audit_module_load_story(bench_fake_image_url, 1);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_story_step_zero_refused_and_container_sent(ctest_t *test) {
    outcall_go single = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_SINGLE, NULL);
    outcall_go container = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_audit_module_load_story(bench_fake_image_url, 1);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &single, 2);
    instagram_audit_module_go(test, &instagram_audit_module_content, &container);
    CHECK_EQ_U64(test, instagram_audit_module_host.count, 1);
    CHECK_EQ_U64(test, instagram_audit_module_host.items[0].kind, CHANNELS_OUTCALL_REQUEST);
}

static void instagram_audit_module_story_zero_images_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_audit_module_load_story(NULL, 0);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 5);
}

static void instagram_audit_module_story_many_images_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_audit_module_load_story(bench_fake_image_url, 2);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 6);
}

static void instagram_audit_module_story_bad_url_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_audit_module_load_story("http://cdn.example.invalid/a.jpg", 1);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_content_not_approved_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, "Caption");
    instagram_audit_module_view.approved = 0;
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_other_publication_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, "Caption");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    event.arg[0] = 0xABu;
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_other_revision_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, "Caption");
    instagram_audit_module_view.revision = 2u;
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_other_channel_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, "Caption");
    instagram_audit_module_view.channel = 4u;
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_unsupported_ops_refused(ctest_t *test) {
    size_t count = sizeof instagram_audit_module_unsupported / sizeof instagram_audit_module_unsupported[0];
    for (size_t index = 0; index < count; index++) {
        outcall_go event = bench_make_go(instagram_audit_module_unsupported[index],
                                         CHANNELS_STEP_SINGLE, "med_1");
        instagram_audit_module_refuse(test, NULL, &event, 1);
    }
}

static void instagram_audit_module_body_over_cap_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(instagram_audit_module_caption, '%', 6000);
    bench_init_view(&instagram_audit_module_view, bench_fake_image_url, NULL);
    instagram_audit_module_view.text = (core_str_t){instagram_audit_module_caption, 6000};
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_content.channels[instagram_audit_module_view.channel - 1u].has_desc = 1u;
    instagram_audit_module_content.channels[instagram_audit_module_view.channel - 1u].desc.caption_max_chars = 9000u;
    instagram_audit_module_go(test, &instagram_audit_module_content, &event);
    instagram_audit_module_expect_result(test, OUTCALL_OUTCOME_TOO_LARGE, 3, 77u);
}

static void instagram_audit_module_other_service_dropped(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    event.service = 4u;
    instagram_audit_module_go(test, NULL, &event);
    CHECK_EQ_U64(test, instagram_audit_module_host.count, 0);
}

static void instagram_audit_module_short_scratch_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 77, 1769889600);
    memset(&instagram_audit_module_host, 0, sizeof instagram_audit_module_host);
    memset(instagram_audit_module_host.items, 0xA5, sizeof instagram_audit_module_host.items);
    instagram_audit_module_host.scratch_bytes = 64;
    head.len = sizeof event;
    CHECK(test, bench_host_run_handler(&instagram_audit_module_host, &instagram_module, &head, &event));
    instagram_audit_module_expect_result(test, OUTCALL_OUTCOME_TOO_LARGE, 3, 77u);
    instagram_audit_module_guard_check(test);
}

static void instagram_audit_module_carousel_missing_children_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    bench_init_carousel_view(&instagram_audit_module_view, "Caption");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_multi_image_invalid_item_ref_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "9");
    bench_init_carousel_view(&instagram_audit_module_view, "Caption");
    bench_load_pc(&instagram_audit_module_content, &instagram_audit_module_view);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
    event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "3");
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

static void instagram_audit_module_check_step_over_max_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, 3u, NULL);
    instagram_audit_module_refuse(test, NULL, &event, 2);
}

static void instagram_audit_module_story_nonempty_ref_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "ctr_ref");
    instagram_audit_module_load_story(bench_fake_image_url, 1);
    instagram_audit_module_refuse(test, &instagram_audit_module_content, &event, 2);
}

CTEST_SUITE("instagram_audit_module_refusal",
            {"text_only_refused", instagram_audit_module_text_only_refused},
            {"non_https_url_refused", instagram_audit_module_non_https_url_refused},
            {"invalid_utf8_refused", instagram_audit_module_invalid_utf8_refused},
            {"container_id_over_length_refused",
             instagram_audit_module_container_id_over_length_refused},
            {"hashtags_over_default_refused", instagram_audit_module_hashtags_over_default_refused},
            {"mentions_over_default_refused", instagram_audit_module_mentions_over_default_refused},
            {"caption_over_2200_refused", instagram_audit_module_caption_over_2200_refused},
            {"carousel_one_image_refused", instagram_audit_module_carousel_one_image_refused},
            {"story_publish_step_refused", instagram_audit_module_story_publish_step_refused},
            {"story_step_zero_refused_and_container_sent",
             instagram_audit_module_story_step_zero_refused_and_container_sent},
            {"story_zero_images_refused", instagram_audit_module_story_zero_images_refused},
            {"story_many_images_refused", instagram_audit_module_story_many_images_refused},
            {"story_bad_url_refused", instagram_audit_module_story_bad_url_refused},
            {"story_nonempty_ref_refused", instagram_audit_module_story_nonempty_ref_refused},
            {"carousel_missing_children_refused", instagram_audit_module_carousel_missing_children_refused},
            {"multi_image_invalid_item_ref_refused",
             instagram_audit_module_multi_image_invalid_item_ref_refused},
            {"check_step_over_max_refused", instagram_audit_module_check_step_over_max_refused},
            {"content_not_approved_refused", instagram_audit_module_content_not_approved_refused},
            {"other_publication_refused", instagram_audit_module_other_publication_refused},
            {"other_revision_refused", instagram_audit_module_other_revision_refused},
            {"other_channel_refused", instagram_audit_module_other_channel_refused},
            {"unsupported_ops_refused", instagram_audit_module_unsupported_ops_refused},
            {"body_over_cap_refused", instagram_audit_module_body_over_cap_refused},
            {"other_service_dropped", instagram_audit_module_other_service_dropped},
            {"short_scratch_refused", instagram_audit_module_short_scratch_refused})
