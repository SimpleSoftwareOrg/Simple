#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static const char button_base[] = "https://www.example.test/events/";
static const char button_send_path[] = "/v4/accounts/100001/locations/200002/localPosts";
static const char button_edit_path[] =
    "/v4/accounts/100001/locations/200002/localPosts/post-abc_1?updateMask=summary,event.title,event.schedule";
static const char button_written_path[] = "/v4/accounts/100001/locations/200002/localPosts/post-abc_1?updateMask=summary";
static const char button_edit_cta_path[] =
    "/v4/accounts/100001/locations/200002/localPosts/post-abc_1?updateMask=summary,event.title,event.schedule,callToAction";
static const char button_json[] =
    "\"callToAction\":{\"actionType\":\"LEARN_MORE\",\"url\":\"https://www.example.test/events/gala-02-01/\"}";

static gbp_bench_sent button_sent;

static uint64_t button_step(uint16_t operation) {
    gbp_request_call call = gbp_bench_call_of(operation, 0);
    channels_call_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.ref_bytes = 10;
    memcpy(arg.ref, "post-abc_1", 10);
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    gbp_bench_fill_pub(&call.outgoing);
    (void)gbp_bench_step_go(&call.outgoing);
    return gbp_bench_last_seq();
}

static bool button_read(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!gbp_bench_output(0, &head, &payload) || head.kind != CHANNELS_OUTCALL_REQUEST) return false;
    memcpy(&button_sent.fixed, payload, sizeof button_sent.fixed);
    if (!gbp_bench_parts_of(&button_sent.fixed, payload + sizeof button_sent.fixed,
                            head.len - (uint32_t)sizeof button_sent.fixed, &button_sent.parts)) return false;
    return gbp_bench_fill_parts(gbp_bench_default_secrets(), &button_sent);
}

static void button_seed(const char *text, const char *base, const char *slug) {
    gbp_post_input post = gbp_bench_post();
    post.summary = core_str_from_cstr(text);
    (void)gbp_bench_open();
    gbp_bench_seed(&post, true, true);
    if (text[0] == 0) gbp_bench_bare();
    gbp_bench_link(base, slug);
}

static bool button_body_holds(const char *needle) {
    return gbp_bench_holds(button_sent.body.ptr, button_sent.body.len, needle);
}

static void t_send_with_address_and_no_text_has_button_and_no_summary(ctest_t *test) {
    button_seed("", button_base, "gala-02-01");
    button_step(CHANNELS_OP_SEND);
    CHECK(test, button_read());
    CHECK(test, gbp_bench_str_is(button_sent.path, button_send_path));
    CHECK(test, button_body_holds(button_json));
    CHECK(test, button_body_holds("\"title\":\"Winter Show\""));
    CHECK(test, !button_body_holds("summary"));
}

static void t_send_with_text_and_no_address_has_no_button(ctest_t *test) {
    button_seed("Full text", "", "gala-02-01");
    button_step(CHANNELS_OP_SEND);
    CHECK(test, button_read());
    CHECK(test, button_body_holds("\"summary\":\"Full text\""));
    CHECK(test, !button_body_holds("callToAction"));
}

static void t_edit_with_button_names_it_in_the_mask_and_keeps_summary(ctest_t *test) {
    button_seed("", button_base, "gala-02-01");
    button_step(CHANNELS_OP_EDIT);
    CHECK(test, button_read());
    CHECK(test, gbp_bench_str_is(button_sent.path, button_edit_cta_path));
    CHECK(test, button_body_holds(button_json));
    CHECK(test, !button_body_holds("summary"));
}

static void t_edit_without_button_keeps_the_old_mask(ctest_t *test) {
    button_seed("Full text", "", "");
    button_step(CHANNELS_OP_EDIT);
    CHECK(test, button_read());
    CHECK(test, gbp_bench_str_is(button_sent.path, button_edit_path));
}

static void written_seed(void) {
    button_seed("Words by hand", button_base, "");
    gbp_bench_written();
}

static void t_a_written_post_is_sent_as_standard_with_its_words_only(ctest_t *test) {
    written_seed();
    button_step(CHANNELS_OP_SEND);
    CHECK(test, button_read());
    CHECK(test, gbp_bench_str_is(button_sent.path, button_send_path));
    CHECK(test, button_body_holds("\"summary\":\"Words by hand\""));
    CHECK(test, button_body_holds("\"topicType\":\"STANDARD\""));
    CHECK(test, !button_body_holds("\"event\""));
    CHECK(test, !button_body_holds("callToAction"));
}

static void t_a_written_post_is_corrected_by_its_words_only(ctest_t *test) {
    written_seed();
    button_step(CHANNELS_OP_EDIT);
    CHECK(test, button_read());
    CHECK(test, gbp_bench_str_is(button_sent.path, button_written_path));
    CHECK(test, button_body_holds("\"topicType\":\"STANDARD\""));
    CHECK(test, !button_body_holds("\"event\""));
}

static void t_send_and_edit_refuse_an_address_that_cannot_be_built(ctest_t *test) {
    static const char *const cases[][2] = {
        {button_base, ""}, {button_base, "../x"}, {button_base, "a?b"}, {button_base, "Gala"},
        {"https://www.example.test", "gala"}, {"https://u@example.test/", "gala"}, {"http://example.test/", "gala"}};
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        button_seed("Full text", cases[idx][0], cases[idx][1]);
        CHECK(test, gbp_bench_is_refused_code(button_step(CHANNELS_OP_SEND), 2));
        CHECK(test, gbp_bench_is_refused_code(button_step(CHANNELS_OP_EDIT), 2));
    }
}

static void t_send_and_edit_refuse_an_ended_event_and_delete_does_not(ctest_t *test) {
    button_seed("Full text", button_base, "gala-02-01");
    gbp_bench_set_now_us(1769911200000000);
    CHECK(test, gbp_bench_is_refused_code(button_step(CHANNELS_OP_SEND), 2));
    CHECK(test, gbp_bench_is_refused_code(button_step(CHANNELS_OP_EDIT), 2));
    button_step(CHANNELS_OP_DELETE);
    CHECK(test, button_read());
    gbp_bench_set_now_us(1769911199000000);
    button_step(CHANNELS_OP_SEND);
    CHECK(test, button_read());
}

CTEST_SUITE("gbp_request_button",
            {"a_written_post_is_sent_as_standard_with_its_words_only", t_a_written_post_is_sent_as_standard_with_its_words_only},
            {"a_written_post_is_corrected_by_its_words_only", t_a_written_post_is_corrected_by_its_words_only},
            {"send_with_address_and_no_text_has_button_and_no_summary",
             t_send_with_address_and_no_text_has_button_and_no_summary},
            {"send_with_text_and_no_address_has_no_button", t_send_with_text_and_no_address_has_no_button},
            {"edit_with_button_names_it_in_the_mask_and_keeps_summary",
             t_edit_with_button_names_it_in_the_mask_and_keeps_summary},
            {"edit_without_button_keeps_the_old_mask", t_edit_without_button_keeps_the_old_mask},
            {"send_and_edit_refuse_an_address_that_cannot_be_built",
             t_send_and_edit_refuse_an_address_that_cannot_be_built},
            {"send_and_edit_refuse_an_ended_event_and_delete_does_not",
             t_send_and_edit_refuse_an_ended_event_and_delete_does_not})
