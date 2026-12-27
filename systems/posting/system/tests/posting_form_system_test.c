#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_composed_kit.h"

enum { FORM_SOON = POSTING_BENCH_START_UTC + 50, FORM_CHANNELS = 5, FORM_TWO_STEPS = 8 | 32 };

static const char FORM_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char FORM_STORED[] = "https://media.example.test/poster/one.webp";
static const char FORM_PLAIN[] = "https://media.example.test/as=jpeg/poster/one.webp";
static const char FORM_IN_A_FORM[] = "https%3A%2F%2Fmedia.example.test%2Fas%3Djpeg%2Fposter%2Fone.webp";
static const char *const FORM_CALLS[FORM_CHANNELS] = {FORM_PLAIN, NULL, FORM_PLAIN, FORM_IN_A_FORM, FORM_IN_A_FORM};
static const char FORM_CONVERTED[] = "https://media.example.test/jpeg/poster/one.webp.jpeg";
static const char FORM_COMPOSED[] = "https://media.example.test/poster/one.png";
static const char FORM_FINISHED[] = "https://media.example.test/poster/one.jpg";

static evstep_rc form_sys_prefix(uint8_t channel, const char *text) {
    return e2e_set_image_prefix(approval_kit_bench(), channel, text);
}

static void form_sys_open(ctest_t *test, uint8_t channel, const char *address) {
    const e2e_image_spec row = {"poster", address};
    approval_kit_open(test, channel, channel == FORM_CHANNELS ? FORM_TWO_STEPS : 0);
    CHECK_EQ_I64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, &row, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, form_sys_prefix(channel, "as=jpeg/"), EVSTEP_DONE);
}

static void form_sys_call(ctest_t *test, uint8_t channel) {
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    if (channel != FORM_CHANNELS) return;
    approval_kit_answer(test, FORM_QUOTA);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
}

static void t_every_service_gets_the_address_with_the_prefix(ctest_t *test) {
    for (uint8_t channel = 1; channel <= FORM_CHANNELS; channel++) {
        if (FORM_CALLS[channel - 1u] == NULL) continue;
        form_sys_open(test, channel, FORM_STORED);
        approval_kit_schedule(test, channel, FORM_SOON);
        form_sys_call(test, channel);
        CHECK_EQ_U64(test, approval_kit_calls(), channel == FORM_CHANNELS ? 2 : 1);
        CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_CALLS[channel - 1u]));
    }
}

static bool form_sys_refusal(const rawfile_record *rec) {
    outcall_result result;
    channels_done_arg done;
    if (rec->head.kind != CHANNELS_OUTCALL_RESULT || rec->head.len != sizeof result) return false;
    memcpy(&result, rec->payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_REFUSED && result.exchanged == 0 && done.flags == CHANNELS_DONE_FLAG_NOT_SENT &&
           done.error_code == CHANNELS_REFUSE_CONTENT_MISSING;
}

static uint32_t form_sys_refusals(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (form_sys_refusal(&rec)) found += 1u;
        offset += rec.size;
    }
    return found;
}

static void t_viber_calls_only_with_a_finished_jpeg(ctest_t *test) {
    form_sys_open(test, 2, FORM_STORED);
    approval_kit_schedule(test, 2, FORM_SOON);
    form_sys_call(test, 2);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK_EQ_U64(test, form_sys_refusals(), 1);
    form_sys_open(test, 2, FORM_FINISHED);
    approval_kit_schedule(test, 2, FORM_SOON);
    form_sys_call(test, 2);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, form_sys_refusals(), 0);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_FINISHED));
}

static void form_sys_picture(ctest_t *test, const char *address) {
    const e2e_image_spec row = {"poster", address};
    CHECK_EQ_I64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, &row, 1), EVSTEP_DONE);
}

static void t_viber_says_at_once_that_a_picture_does_not_go(ctest_t *test) {
    char more[64];
    form_sys_open(test, 2, FORM_STORED);
    approval_kit_draft(test, 2);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not approved: this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of"
                                  " this post ends otherwise. Give the event a .jpg or .jpeg picture in the calendar"));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("cannot go out: this channel takes only pictures whose address ends in .jpg or .jpeg"));
    form_sys_picture(test, FORM_FINISHED);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, !approval_kit_says("cannot go out"));
    CHECK(test, approval_kit_approve(test));
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)POSTING_BENCH_START_UTC + 1000);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, form_sys_refusals(), 0);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_FINISHED));
}

static void form_sys_viber_hears_the_way(ctest_t *test) {
    static const char way[] = "posting_rule_set with kind image_form and a prefix such as jpeg/*.jpeg.";
    form_sys_open(test, 2, FORM_STORED);
    approval_kit_draft(test, 2);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says(way));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(way));
}

static void t_viber_takes_a_webp_by_an_address_that_ends_in_jpeg(ctest_t *test) {
    char more[64];
    form_sys_viber_hears_the_way(test);
    CHECK_EQ_I64(test, form_sys_prefix(2, "jpeg/*.jpeg"), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("image: poster https://media.example.test/jpeg/poster/one.webp.jpeg\n"));
    CHECK(test, !approval_kit_says("cannot go out"));
    CHECK(test, approval_kit_approve(test));
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)POSTING_BENCH_START_UTC + 1000);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_CONVERTED));
}

static void t_an_older_star_keeps_its_meaning_after_a_restart(ctest_t *test) {
    form_sys_open(test, 1, FORM_STORED);
    CHECK_EQ_I64(test, form_sys_prefix(1, "as*jpeg/"), EVSTEP_DONE);
    approval_kit_schedule(test, 1, FORM_SOON);
    approval_kit_restart(test);
    form_sys_call(test, 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "https://media.example.test/as*jpeg/poster/one.webp"));
}

static void t_a_composed_picture_for_viber_is_refused_at_once(ctest_t *test) {
    form_sys_open(test, 2, FORM_FINISHED);
    composed_kit_draft(test, 2);
    CHECK_EQ_I64(test, composed_kit_picture(FORM_STORED), EVSTEP_DONE);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("ends otherwise. Give another picture with compose, using only post_id and image_url"));
    CHECK_EQ_I64(test, composed_kit_picture(FORM_FINISHED), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
}

static void t_an_older_approval_with_such_a_picture_is_told(ctest_t *test) {
    form_sys_open(test, 2, FORM_STORED);
    approval_kit_schedule(test, 2, FORM_SOON);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("not sent: this channel takes only pictures whose address ends in .jpg or .jpeg"));
    form_sys_call(test, 2);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void form_sys_leave_jpeg_out(ctest_t *test) {
    editorial_channel_desc desc = {.text_max_chars = 2200, .caption_max_chars = 1024, .image_max_bytes = 5242880, .sched_max_s = 86400,
                                   .media_formats = EDITORIAL_MEDIA_PNG, .image_max = 4, .channel = 2, .mode = 1, .service = 2,
                                   .enabled = 1, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1, .langs = {'e', 'n'},
                                   .name_bytes = 4};
    static _Alignas(8) unsigned char room[sizeof desc + 4];
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "chan", 4);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE);
}

static void t_a_setting_without_jpeg_is_told_to_an_owner(ctest_t *test) {
    form_sys_open(test, 2, FORM_FINISHED);
    approval_kit_draft(test, 2);
    form_sys_leave_jpeg_out(test);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not approved: this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out."
                                  " An owner sets media_formats of this channel to 1"));
}

static void form_sys_answer_with_headers(ctest_t *test) {
    static const char body[] = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":4912661846655238145}";
    outcall_answered_headers answer = {.go_seq = e2e_latest_go_seq(approval_kit_bench(), 0), .body_bytes = sizeof body - 1u,
                                       .status = 200, .exchanged = 1};
    static _Alignas(8) unsigned char room[sizeof answer + sizeof body];
    memcpy(room, &answer, sizeof answer);
    memcpy(room + sizeof answer, body, sizeof body - 1u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_OUTCALL_ANSWERED_HEADERS, room,
                                          sizeof answer + sizeof body - 1u), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void t_a_live_post_hears_nothing_of_the_ending(ctest_t *test) {
    form_sys_open(test, 2, FORM_FINISHED);
    approval_kit_schedule(test, 2, FORM_SOON);
    form_sys_call(test, 2);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    form_sys_answer_with_headers(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    form_sys_leave_jpeg_out(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, !approval_kit_says("this channel takes only"));
    form_sys_picture(test, FORM_STORED);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("this post is live"));
    CHECK(test, !approval_kit_says("this channel takes only"));
}

static void t_the_prefix_holds_after_a_restart(ctest_t *test) {
    form_sys_open(test, 1, FORM_STORED);
    approval_kit_schedule(test, 1, FORM_SOON);
    approval_kit_restart(test);
    form_sys_call(test, 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_PLAIN));
}

static void t_show_names_the_address_that_goes_out(ctest_t *test) {
    form_sys_open(test, 1, FORM_STORED);
    approval_kit_draft(test, 1);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("image: poster https://media.example.test/as=jpeg/poster/one.webp\n"));
    CHECK_EQ_I64(test, form_sys_prefix(1, ""), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("image: poster https://media.example.test/poster/one.webp\n"));
}

static void t_a_webp_without_a_prefix_is_refused_before_the_approval(ctest_t *test) {
    static const char *const words[FORM_CHANNELS] = {"Telegram does not take WebP pictures", NULL, "Google does not take WebP pictures",
                                                     "Facebook does not take WebP pictures", "Instagram does not take WebP pictures"};
    for (uint8_t channel = 1; channel <= FORM_CHANNELS; channel++) {
        if (words[channel - 1u] == NULL) continue;
        form_sys_open(test, channel, FORM_STORED);
        CHECK_EQ_I64(test, form_sys_prefix(channel, ""), EVSTEP_DONE);
        approval_kit_draft(test, channel);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(words[channel - 1u]));
        CHECK(test, !approval_kit_approve(test));
        CHECK(test, approval_kit_says(words[channel - 1u]) && approval_kit_says("posting_rule_set with kind image_form"));
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
        CHECK_EQ_I64(test, form_sys_prefix(channel, "as=jpeg/"), EVSTEP_DONE);
        CHECK(test, approval_kit_approve(test));
    }
}

static const char FORM_NOT_JUDGED[] = "picture: the format of a picture could not be judged, because its address has no known ending."
                                      " Open it and look before you approve.\n";

static bool form_sys_shows(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    return approval_kit_says(words);
}

static void t_a_picture_without_a_known_ending_is_told_by_show(ctest_t *test) {
    form_sys_open(test, 3, "https://media.example.test/poster/one");
    approval_kit_draft(test, 3);
    CHECK(test, !form_sys_shows(test, FORM_NOT_JUDGED));
    CHECK_EQ_I64(test, form_sys_prefix(3, ""), EVSTEP_DONE);
    CHECK(test, form_sys_shows(test, FORM_NOT_JUDGED));
    CHECK(test, !approval_kit_says("cannot go out"));
    CHECK(test, approval_kit_approve(test));
}

static void t_a_known_ending_that_is_not_listed_is_refused(ctest_t *test) {
    form_sys_open(test, 3, "https://media.example.test/poster/one.avif");
    CHECK_EQ_I64(test, form_sys_prefix(3, ""), EVSTEP_DONE);
    approval_kit_draft(test, 3);
    CHECK(test, form_sys_shows(test, "Google does not take AVIF pictures"));
    CHECK(test, !approval_kit_says(FORM_NOT_JUDGED));
    CHECK(test, !approval_kit_approve(test));
    form_sys_picture(test, FORM_FINISHED);
    CHECK(test, !form_sys_shows(test, FORM_NOT_JUDGED));
    CHECK(test, approval_kit_approve(test));
}

static void t_a_composed_picture_goes_as_it_was_stored(ctest_t *test) {
    form_sys_open(test, 1, FORM_STORED);
    composed_kit_draft(test, 1);
    CHECK_EQ_I64(test, composed_kit_picture(FORM_STORED), EVSTEP_DONE);
    CHECK(test, !approval_kit_approve(test) && approval_kit_says("Telegram does not take WebP pictures"));
    CHECK_EQ_I64(test, composed_kit_picture(FORM_COMPOSED), EVSTEP_DONE);
    composed_kit_schedule(test, POSTING_BENCH_START_UTC + 1000);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_COMPOSED));
}

static void t_a_picture_that_cannot_take_the_prefix_is_refused(ctest_t *test) {
    char address[250] = {0};
    memset(address, 'x', 249);
    memcpy(address, "https://media.example.test/", 27);
    form_sys_open(test, 1, address);
    approval_kit_draft(test, 1);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not approved: with this channel's picture prefix, the address of a picture is too long, so the post would"
                                  " go out without it."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("image: poster (will not be sent: its address cannot take the channel's picture prefix)\n"));
    CHECK_EQ_I64(test, form_sys_prefix(1, ""), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
}

static void t_a_prefix_that_leaves_no_address_stops_an_approved_post(ctest_t *test) {
    char address[250] = {0};
    memset(address, 'x', 249);
    memcpy(address, "https://media.example.test/", 27);
    for (uint8_t channel = 1; channel <= FORM_CHANNELS; channel++) {
        form_sys_open(test, channel, address);
        CHECK_EQ_I64(test, form_sys_prefix(channel, ""), EVSTEP_DONE);
        approval_kit_schedule(test, channel, FORM_SOON);
        CHECK_EQ_I64(test, form_sys_prefix(channel, "as=jpeg/"), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "xxxxxxxx"));
    }
}

static void t_a_prefix_changed_after_the_container_reaches_no_call(ctest_t *test) {
    form_sys_open(test, FORM_CHANNELS, FORM_STORED);
    approval_kit_schedule(test, FORM_CHANNELS, FORM_SOON);
    form_sys_call(test, FORM_CHANNELS);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_IN_A_FORM));
    approval_kit_answer(test, "{\"id\":\"ctr_1\"}");
    CHECK_EQ_I64(test, form_sys_prefix(FORM_CHANNELS, "as=wide/"), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK(test, approval_kit_calls() <= 3);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "as%3Dwide"));
}

CTEST_SUITE("posting_form_system",
            {"every_service_gets_the_address_with_the_prefix", t_every_service_gets_the_address_with_the_prefix},
            {"viber_calls_only_with_a_finished_jpeg", t_viber_calls_only_with_a_finished_jpeg},
            {"viber_says_at_once_that_a_picture_does_not_go", t_viber_says_at_once_that_a_picture_does_not_go},
            {"viber_takes_a_webp_by_an_address_that_ends_in_jpeg", t_viber_takes_a_webp_by_an_address_that_ends_in_jpeg},
            {"an_older_star_keeps_its_meaning_after_a_restart", t_an_older_star_keeps_its_meaning_after_a_restart},
            {"a_composed_picture_for_viber_is_refused_at_once", t_a_composed_picture_for_viber_is_refused_at_once},
            {"an_older_approval_with_such_a_picture_is_told", t_an_older_approval_with_such_a_picture_is_told},
            {"a_setting_without_jpeg_is_told_to_an_owner", t_a_setting_without_jpeg_is_told_to_an_owner},
            {"a_live_post_hears_nothing_of_the_ending", t_a_live_post_hears_nothing_of_the_ending},
            {"the_prefix_holds_after_a_restart", t_the_prefix_holds_after_a_restart},
            {"show_names_the_address_that_goes_out", t_show_names_the_address_that_goes_out},
            {"a_webp_without_a_prefix_is_refused_before_the_approval", t_a_webp_without_a_prefix_is_refused_before_the_approval},
            {"a_picture_without_a_known_ending_is_told_by_show", t_a_picture_without_a_known_ending_is_told_by_show},
            {"a_known_ending_that_is_not_listed_is_refused", t_a_known_ending_that_is_not_listed_is_refused},
            {"a_composed_picture_goes_as_it_was_stored", t_a_composed_picture_goes_as_it_was_stored},
            {"a_picture_that_cannot_take_the_prefix_is_refused", t_a_picture_that_cannot_take_the_prefix_is_refused},
            {"a_prefix_changed_after_the_container_reaches_no_call", t_a_prefix_changed_after_the_container_reaches_no_call},
            {"a_prefix_that_leaves_no_address_stops_an_approved_post", t_a_prefix_that_leaves_no_address_stops_an_approved_post})
