#include <string.h>

#include "systems/posting/system/tests/posting_composed_kit.h"

enum { FORM_SOON = POSTING_BENCH_START_UTC + 50, FORM_CHANNELS = 5, FORM_TWO_STEPS = 8 | 32 };

static const char FORM_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char FORM_STORED[] = "https://media.example.test/poster/one.webp";
static const char FORM_PLAIN[] = "https://media.example.test/as=jpeg/poster/one.webp";
static const char FORM_IN_A_FORM[] = "https%3A%2F%2Fmedia.example.test%2Fas%3Djpeg%2Fposter%2Fone.webp";
static const char *const FORM_CALLS[FORM_CHANNELS] = {FORM_PLAIN, NULL, FORM_PLAIN, FORM_IN_A_FORM, FORM_IN_A_FORM};
static const char FORM_FINISHED[] = "https://media.example.test/poster/one.jpg";

static evstep_rc form_sys_prefix(uint8_t channel, const char *text) {
    static _Alignas(8) unsigned char room[sizeof(editorial_image_form_set) + EDITORIAL_IMAGE_PREFIX_MAX];
    editorial_image_form_set form = {.channel = channel};
    size_t len = strlen(text);
    if (len > EDITORIAL_IMAGE_PREFIX_MAX) return EVSTEP_ARG;
    memcpy(&form.prefix_bytes, &len, sizeof form.prefix_bytes);
    memcpy(room, &form, sizeof form);
    memcpy(room + sizeof form, text, len);
    return posting_bench_step(approval_kit_bench(), EDITORIAL_IMAGE_FORM_SET, room, (uint32_t)(sizeof form + len));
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

static void t_a_composed_picture_goes_as_it_was_stored(ctest_t *test) {
    form_sys_open(test, 1, FORM_STORED);
    composed_kit_draft(test, 1);
    CHECK_EQ_I64(test, composed_kit_picture(FORM_STORED), EVSTEP_DONE);
    composed_kit_schedule(test, POSTING_BENCH_START_UTC + 1000);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), FORM_STORED));
}

static void t_a_picture_that_cannot_take_the_prefix_is_refused(ctest_t *test) {
    char address[250] = {0};
    memset(address, 'x', 249);
    memcpy(address, "https://media.example.test/", 27);
    form_sys_open(test, 1, address);
    approval_kit_draft(test, 1);
    CHECK(test, !approval_kit_approve(test));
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
            {"the_prefix_holds_after_a_restart", t_the_prefix_holds_after_a_restart},
            {"show_names_the_address_that_goes_out", t_show_names_the_address_that_goes_out},
            {"a_composed_picture_goes_as_it_was_stored", t_a_composed_picture_goes_as_it_was_stored},
            {"a_picture_that_cannot_take_the_prefix_is_refused", t_a_picture_that_cannot_take_the_prefix_is_refused},
            {"a_prefix_changed_after_the_container_reaches_no_call", t_a_prefix_changed_after_the_container_reaches_no_call},
            {"a_prefix_that_leaves_no_address_stops_an_approved_post", t_a_prefix_that_leaves_no_address_stops_an_approved_post})
