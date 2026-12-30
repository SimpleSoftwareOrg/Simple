#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

static posting_content_state ref_content;
static posting_content_approval ref_found;
static approval_words_post ref_post;
static posting_page_room ref_room;
static posting_parts ref_parts;
static posting_route_address ref_pic;
static posting_columns_waiting ref_built;
static char ref_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char ref_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char ref_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char ref_moment[POSTING_PAGE_MOMENT_BYTES];
static char ref_lang[POSTING_PAGE_LANG_BYTES];
static uint8_t ref_post_id[EDITORIAL_ID_BYTES];
static uint8_t ref_event_id[EDITORIAL_ID_BYTES];
static posting_pictures_held ref_pic_held;
static posting_pictures_image ref_pic_img;
static uint8_t ref_pub_id[EDITORIAL_ID_BYTES];

static void ref_reset_content(void) {
    ref_content.posts[0].used = 1u;
    memcpy(ref_content.posts[0].post_id, ref_post_id, EDITORIAL_ID_BYTES);
    memcpy(ref_content.posts[0].event_id, ref_event_id, EDITORIAL_ID_BYTES);
    ref_content.posts[0].channel = 1u;
    ref_content.posts[0].revision = 2u;
    ref_content.posts[0].brand = 1u;
    ref_content.posts[0].state = EDITORIAL_POST_DRAFT;
    ref_content.posts[0].event_start_utc = 1800864000;
    ref_content.posts[0].text_bytes = 5u;
    memcpy(ref_content.posts[0].text, "Hello", 5u);
    memcpy(ref_content.posts[0].lang, "en", 2u);
    ref_content.events[0].used = 1u;
    ref_content.events[0].has_core = 1u;
    ref_content.events[0].brand = 1u;
    ref_content.events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    ref_content.events[0].start_utc = 1800864000;
    ref_content.events[0].end_utc = 1800871200;
    memcpy(ref_content.events[0].event_id, ref_event_id, EDITORIAL_ID_BYTES);
}

static void ref_reset_channel(void) {
    ref_content.channels[0].has_desc = 1u;
    ref_content.channels[0].enabled = 1u;
    ref_content.channels[0].mode = EDITORIAL_MODE_API;
    ref_content.channels[0].desc.channel = 1u;
    ref_content.channels[0].desc.mode = EDITORIAL_MODE_API;
    ref_content.channels[0].desc.enabled = 1u;
    ref_content.channels[0].desc.service = 1u;
    ref_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    ref_content.channels[0].desc.media_formats = EDITORIAL_MEDIA_ANY;
    ref_content.places.routes[0] = (posting_route_row){
        .route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 15u, .enabled = 1u,
        .lang = {'e', 'n'}, .used = 1u};
    ref_content.times.has_newest = 1u;
    ref_content.times.newest_us = 1800000000LL * 1000000LL;
}

static void ref_reset(void) {
    memset(&ref_content, 0, sizeof ref_content);
    memset(&ref_found, 0, sizeof ref_found);
    memset(&ref_parts, 0, sizeof ref_parts);
    memset(ref_post_id, 0x10, EDITORIAL_ID_BYTES);
    memset(ref_event_id, 0x20, EDITORIAL_ID_BYTES);
    memset(ref_pub_id, 0x30, EDITORIAL_ID_BYTES);
    ref_content.has_image_base = 1u;
    ref_content.image_base_bytes = 20u;
    memcpy(ref_content.image_base, "https://img.example/", 20u);
    ref_reset_content();
    ref_reset_channel();
    ref_post = (approval_words_post){
        .content = &ref_content, .post_id = ref_post_id, .event_id = ref_event_id,
        .channel = 1u, .revision = 2u, .state = EDITORIAL_POST_DRAFT, .event_start_utc = 1800864000};
    ref_room = (posting_page_room){
        .row_text = ref_row_text, .row_text_cap = sizeof ref_row_text,
        .channel = ref_channel, .channel_cap = sizeof ref_channel,
        .beginning = ref_beginning, .beginning_cap = sizeof ref_beginning,
        .moment = ref_moment, .moment_cap = sizeof ref_moment,
        .lang = ref_lang, .picture = &ref_pic, .parts = &ref_parts};
}

static void ref_add_pub(uint32_t rev, uint8_t state, uint8_t with_follow) {
    posting_content_pub *pub = &ref_content.pubs[0];
    memset(pub, 0, sizeof *pub);
    pub->used = 1u;
    memcpy(pub->pub_id, ref_pub_id, EDITORIAL_ID_BYTES);
    memcpy(pub->post_id, ref_post_id, EDITORIAL_ID_BYTES);
    pub->channel = 1u;
    pub->revision = rev;
    pub->state = state;
    pub->mode = POSTING_BOOK_MODE_API;
    if (state == EDITORIAL_PUB_LIVE_STATE) {
        pub->remote_id_bytes = 2u;
        memcpy(pub->remote_id, "42", 2u);
    }
    if (state == EDITORIAL_PUB_IN_FLIGHT_STATE) {
        pub->sent.is_under_way = 1u;
        pub->sent.has_left = 1u;
    }
    if (with_follow != 0u) {
        pub->deletion = POSTING_BOOK_DELETION_RUNS;
        pub->sent.withdrawn_for = 1u;
    }
}

static void ref_add_pic(const char *url) {
    posting_pictures_change change = {.count = 1u};
    memset(&ref_pic_held, 0, sizeof ref_pic_held);
    memset(&ref_pic_img, 0, sizeof ref_pic_img);
    ref_pic_img.order = 1u;
    ref_pic_img.var_len = 6u;
    ref_pic_img.url_len = (uint16_t)strlen(url);
    memcpy(change.event_id, ref_event_id, EDITORIAL_ID_BYTES);
    memcpy(ref_pic_img.variant, "poster", 6u);
    memcpy(ref_pic_img.url, url, strlen(url));
    change.images = &ref_pic_img;
    (void)posting_pictures_set(&ref_content.pictures, &change, &ref_pic_held);
    ref_content.events[0].has_images = 1u;
    ref_content.events[0].images_count = 1u;
    ref_content.events[0].images[0] = ref_pic_img;
    ref_content.posts[0].image_count = 1u;
    memcpy(ref_content.posts[0].images, "poster", 6u);
}

static void ref_check(ctest_t *test, const char *want_prefix) {
    posting_page_wait_row input = {
        .content = &ref_content, .refuse_post = &ref_post, .refuse_found = &ref_found,
        .event_id = ref_event_id, .has_post_id = 1u, .channel = 1u, .group = 1u};
    posting_view_buf buf = {.data = ref_row_text, .cap = sizeof ref_row_text, .parts = &ref_parts};
    size_t want_len = strlen(want_prefix);
    memcpy(input.item_id, ref_post_id, EDITORIAL_ID_BYTES);
    memcpy(input.post_id, ref_post_id, EDITORIAL_ID_BYTES);
    posting_page_build_wait(&input, &buf, &ref_room, &ref_built);
    CHECK(test, ref_built.item.step.len >= want_len);
    if (ref_built.item.step.len >= want_len) {
        CHECK_EQ_MEM(test, ref_built.item.step.ptr, want_len, want_prefix, want_len);
    }
}

static void t_refuse_leads_group_one(ctest_t *test) {
    ref_reset();
    ref_content.events[0].status = 0u;
    ref_check(test, "Publish it there first.");
    ref_reset();
    ref_content.events[0].status = POSTING_CONTENT_STATUS_CANCELLED;
    ref_check(test, "Nothing goes out for it");
    ref_reset();
    ref_content.posts[0].image_count = 1u;
    memcpy(ref_content.posts[0].images, "poster", 6u);
    ref_check(test, "Change the pictures with edit,");
    ref_reset();
    ref_content.channels[0].desc.service = 2u;
    ref_content.channels[0].desc.media_formats = EDITORIAL_MEDIA_JPEG;
    ref_add_pic("https://img.example/a.png");
    ref_check(test, "Give the event a .jpg");
    ref_reset();
    ref_content.channels[0].desc.service = 2u;
    ref_content.channels[0].desc.media_formats = EDITORIAL_MEDIA_PNG;
    ref_add_pic("https://img.example/a.png");
    ref_check(test, "An owner sets ");
}

static void ref_set_begun(void) {
    ref_content.events[0].start_utc = 1800000000;
    ref_content.posts[0].event_start_utc = 1800000000;
    ref_post.event_start_utc = 1800000000;
    ref_content.times.has_newest = 1u;
    ref_content.times.newest_us = 1800001000LL * 1000000LL;
}

static void ref_set_take_down(uint8_t with_follow) {
    ref_reset();
    ref_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, with_follow);
    (void)posting_content_kit_approve(&ref_content, ref_post_id);
    ref_content.posts[0].approval_form = 1u;
    ref_content.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    ref_post.state = EDITORIAL_POST_APPROVED_STATE;
}

static void t_refuse_leads_group_two(ctest_t *test) {
    ref_reset();
    posting_approval_mark_no_event(ref_event_id);
    memcpy(ref_content.posts[0].event_id, ref_event_id, EDITORIAL_ID_BYTES);
    ref_content.posts[0].image_count = 1u;
    memcpy(ref_content.posts[0].images, "poster", 6u);
    ref_check(test, "Give another picture with compose,");
    ref_set_take_down(0u);
    ref_check(test, "Take the old post down first:");
    ref_set_take_down(1u);
    ref_check(test, "If `alerts` says ");
    ref_reset();
    ref_content.posts[0].state = EDITORIAL_POST_STALE_STATE;
    ref_post.state = EDITORIAL_POST_STALE_STATE;
    ref_content.posts[0].lost_why = POSTING_APPROVAL_NO_TEXT;
    ref_check(test, "Call edit with text set");
    ref_reset();
    ref_set_begun();
    ref_check(test, "Call withdraw to close");
}

static void ref_set_cannot_take(void) {
    ref_reset();
    ref_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 1u);
    ref_content.pubs[0].deletion = POSTING_BOOK_DELETION_KEPT;
    ref_content.posts[0].older_live = POSTING_CONTENT_LIVE_KEPT;
    (void)posting_content_kit_approve(&ref_content, ref_post_id);
    ref_content.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    ref_post.state = EDITORIAL_POST_APPROVED_STATE;
    ref_post.for_send = 1u;
    ref_content.posts[0].approval_form = 2u;
}

static void t_refuse_leads_group_three(ctest_t *test) {
    ref_reset();
    ref_content.channels[0].desc.flags = 0u;
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    ref_set_begun();
    ref_check(test, "Call reject to close");
    ref_reset();
    ref_content.channels[0].desc.flags = 0u;
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    ref_content.posts[0].state = EDITORIAL_POST_STALE_STATE;
    ref_content.posts[0].lost_why = POSTING_APPROVAL_OLD_ONLINE;
    ref_post.state = EDITORIAL_POST_STALE_STATE;
    ref_set_begun();
    ref_check(test, "The post that is online stays");
    ref_reset();
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    ref_content.posts[0].state = EDITORIAL_POST_STALE_STATE;
    ref_post.state = EDITORIAL_POST_STALE_STATE;
    ref_content.posts[0].lost_why = POSTING_APPROVAL_OLD_CAME;
    ref_check(test, "Look at it with show,");
    ref_set_cannot_take();
    ref_check(test, "This channel cannot take");
    ref_reset();
    ref_content.posts[0].used = 0u;
    ref_check(test, "If it is online, correct");
}

static void t_refuse_leads_group_four(ctest_t *test) {
    ref_reset();
    ref_add_pub(2u, EDITORIAL_PUB_IN_FLIGHT_STATE, 0u);
    ref_check(test, "Wait a minute, then call waiting");
    ref_reset();
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    for (uint32_t idx = 1u; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        ref_content.pubs[idx].used = 1u;
    }
    ref_check(test, "Tell the operator;");
    ref_reset();
    ref_add_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    (void)posting_content_kit_approve(&ref_content, ref_post_id);
    ref_content.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    ref_post.state = EDITORIAL_POST_APPROVED_STATE;
    ref_post.for_send = 1u;
    ref_content.posts[0].approval_form = 2u;
    ref_check(test, "To send it as a new post,");
    ref_reset();
    ref_content.places.routes[0].enabled = 0u;
    ref_check(test, "To post it all the same, write it with compose.");
    ref_reset();
    ref_add_pub(1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    ref_content.pubs[0].due_utc = 1800000600;
    ref_check(test, "Simple is still looking whether it is online, ");
    ref_content.pubs[0].mode = POSTING_BOOK_MODE_DESK;
    ref_check(test, "Settle that first: call resolve with ");
}

static void t_refuse_cannot_label(ctest_t *test) {
    posting_page_wait_row input = {
        .content = &ref_content, .refuse_post = &ref_post, .refuse_found = &ref_found,
        .event_id = ref_event_id, .has_post_id = 1u, .channel = 1u, .group = 1u};
    posting_view_buf buf = {.data = ref_row_text, .cap = sizeof ref_row_text, .parts = &ref_parts};
    const char *want = "nothing, `approve` refuses this post now: post text is not valid UTF-8.";
    ref_reset();
    ref_post.will.kind = APPROVAL_WORDS_CANNOT;
    ref_post.will.why = 47u;
    memcpy(input.item_id, ref_post_id, EDITORIAL_ID_BYTES);
    memcpy(input.post_id, ref_post_id, EDITORIAL_ID_BYTES);
    posting_page_build_wait(&input, &buf, &ref_room, &ref_built);
    CHECK_EQ_U64(test, ref_built.item.needs.len, strlen(want));
    if (ref_built.item.needs.len == strlen(want)) {
        CHECK_EQ_MEM(test, ref_built.item.needs.ptr, ref_built.item.needs.len, want, strlen(want));
    }
}

static void ref_check_with_step(ctest_t *test, const char *given_step, uint8_t is_general,
                                const char *want_prefix) {
    posting_page_wait_row input = {
        .content = &ref_content, .refuse_post = &ref_post, .refuse_found = &ref_found,
        .event_id = ref_event_id, .has_post_id = 1u, .channel = 1u, .group = 1u,
        .step_is_general = is_general};
    posting_view_buf buf = {.data = ref_row_text, .cap = sizeof ref_row_text, .parts = &ref_parts};
    size_t want_len = strlen(want_prefix);
    memset(&ref_parts, 0, sizeof ref_parts);
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, " do=", given_step);
    memcpy(input.item_id, ref_post_id, EDITORIAL_ID_BYTES);
    memcpy(input.post_id, ref_post_id, EDITORIAL_ID_BYTES);
    posting_page_build_wait(&input, &buf, &ref_room, &ref_built);
    CHECK(test, ref_built.item.step.len >= want_len);
    if (ref_built.item.step.len >= want_len) {
        CHECK_EQ_MEM(test, ref_built.item.step.ptr, want_len, want_prefix, want_len);
    }
}

static void t_refuse_general_step_yields_to_better(ctest_t *test) {
    static const char general[] =
        "look at it with show; `approve` refuses this post now, and show says why";
    ref_reset();
    ref_content.events[0].status = 0u;
    ref_check_with_step(test, general, 1u, "Publish it there first.");
    ref_reset();
    ref_content.events[0].status = 0u;
    ref_check_with_step(test, "Keep this specific step.", 0u, "Keep this specific step.");
    ref_reset();
    ref_post.will.kind = APPROVAL_WORDS_CANNOT;
    ref_post.will.why = 47u;
    ref_check_with_step(test, general, 1u, general);
}

CTEST_SUITE("posting_page_refuse",
            {"refuse_leads_group_one", t_refuse_leads_group_one},
            {"refuse_leads_group_two", t_refuse_leads_group_two},
            {"refuse_leads_group_three", t_refuse_leads_group_three},
            {"refuse_leads_group_four", t_refuse_leads_group_four},
            {"refuse_cannot_label", t_refuse_cannot_label},
            {"refuse_general_step_yields_to_better", t_refuse_general_step_yields_to_better})
