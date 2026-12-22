#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t plan_one;
static deskplan_t plan_two;
static char out_room[4096];
static char copy_room[1024];

static void deskplan_check_roundtrip(ctest_t *test, const char *text, size_t len) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK_EQ_U64(test, deskplan_parse((core_str_t){text, len}, &plan_one, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, deskplan_write(&plan_one, &out), DESKPLAN_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), text, len);
    CHECK_EQ_U64(test, deskplan_parse(core_buf_str(&out), &plan_two, &err), DESKPLAN_OK);
    CHECK(test, deskplan_test_equal(&plan_one, &plan_two));
}

static void deskplan_check_example_head(ctest_t *test, const deskplan_t *plan) {
    CHECK_EQ_STR(test, plan->name, "local_form");
    CHECK_EQ_U64(test, plan->name_len, 10);
    CHECK_EQ_U64(test, plan->job, DESKPLAN_JOB_CREATE);
    CHECK_EQ_U64(test, plan->format_ver, 2);
    CHECK_EQ_U64(test, plan->total_wait_ms, 23000);
    CHECK_EQ_U64(test, plan->host_count, 2);
    CHECK_EQ_STR(test, plan->hosts[0].pattern, "form.test.example");
    CHECK_EQ_U64(test, plan->hosts[0].wildcard, 0);
    CHECK_EQ_STR(test, plan->hosts[1].pattern, "*.media.test.example");
    CHECK_EQ_U64(test, plan->hosts[1].wildcard, 1);
    CHECK_EQ_U64(test, plan->frame_host_count, 1);
    CHECK_EQ_STR(test, plan->frame_hosts[0].pattern, "player.test.example");
    CHECK_EQ_U64(test, plan->frame_hosts[0].len, 19);
    CHECK_EQ_U64(test, plan->start.scheme, DESKPLAN_SCHEME_HTTPS);
    CHECK_EQ_STR(test, plan->start.host, "form.test.example");
    CHECK_EQ_STR(test, plan->start.path, "/new");
    CHECK_EQ_U64(test, plan->signed_in.kind, DESKPLAN_CTRL_TEXT);
    CHECK_EQ_STR(test, plan->signed_in.text, "Signed in as test_club");
}

static void deskplan_check_example_ctrls(ctest_t *test, const deskplan_t *plan) {
    CHECK_EQ_U64(test, plan->control_count, 6);
    CHECK_EQ_STR(test, plan->controls[0].name, "title");
    CHECK_EQ_U64(test, plan->controls[0].kind, DESKPLAN_CTRL_ENTRY);
    CHECK_EQ_STR(test, plan->controls[0].text, "Title");
    CHECK_EQ_STR(test, plan->controls[1].name, "kind");
    CHECK_EQ_U64(test, plan->controls[1].kind, DESKPLAN_CTRL_COMBO);
    CHECK_EQ_STR(test, plan->controls[1].text, "Category");
    CHECK_EQ_STR(test, plan->controls[2].name, "agree");
    CHECK_EQ_U64(test, plan->controls[2].kind, DESKPLAN_CTRL_RADIO);
    CHECK_EQ_STR(test, plan->controls[2].text, "Public");
    CHECK_EQ_STR(test, plan->controls[3].name, "picture");
    CHECK_EQ_U64(test, plan->controls[3].kind, DESKPLAN_CTRL_BUTTON);
    CHECK_EQ_STR(test, plan->controls[3].text, "Picture");
    CHECK_EQ_STR(test, plan->controls[4].name, "publish");
    CHECK_EQ_U64(test, plan->controls[4].kind, DESKPLAN_CTRL_BUTTON);
    CHECK_EQ_STR(test, plan->controls[4].text, "Publish");
    CHECK_EQ_U64(test, plan->forbidden_count, 1);
    CHECK_EQ_STR(test, plan->forbidden[0].text, "Delete");
    CHECK_EQ_U64(test, plan->screen_count, 2);
    CHECK_EQ_STR(test, plan->screens[0].name, "form");
    CHECK_EQ_STR(test, plan->screens[0].path, "/new");
    CHECK_EQ_U64(test, plan->screens[0].control_count, 5);
    CHECK_EQ_STR(test, plan->screens[1].name, "live");
    CHECK_EQ_STR(test, plan->screens[1].path, "/event/");
    CHECK_EQ_U64(test, plan->screens[1].control_count, 0);
}

static void deskplan_check_example_tail(ctest_t *test, const deskplan_t *plan) {
    CHECK_EQ_U64(test, plan->step_count, 6);
    CHECK_EQ_U64(test, plan->steps[0].kind, DESKPLAN_STEP_OPEN);
    CHECK_EQ_U64(test, plan->steps[0].wait_ms, 8000);
    CHECK_EQ_U64(test, plan->steps[1].kind, DESKPLAN_STEP_TYPE);
    CHECK_EQ_U64(test, plan->steps[1].arg, DESKPLAN_FIELD_TITLE);
    CHECK_EQ_U64(test, plan->steps[2].kind, DESKPLAN_STEP_SELECT);
    CHECK_EQ_STR(test, plan->steps[2].text, "Party");
    CHECK_EQ_U64(test, plan->steps[3].kind, DESKPLAN_STEP_CHECK);
    CHECK_EQ_U64(test, plan->steps[4].kind, DESKPLAN_STEP_UPLOAD);
    CHECK_EQ_U64(test, plan->steps[4].arg, DESKPLAN_MEDIA_IMAGE_1);
    CHECK_EQ_STR(test, plan->steps[4].text, "image_1.png");
    CHECK_EQ_U64(test, plan->steps[5].kind, DESKPLAN_STEP_SCROLL);
    CHECK_EQ_U64(test, plan->compare_count, 1);
    CHECK_EQ_U64(test, plan->compares[0].control_index, 0);
    CHECK_EQ_U64(test, plan->compares[0].field_kind, DESKPLAN_FIELD_TITLE);
    CHECK_EQ_U64(test, plan->gate.present, 1);
    CHECK_EQ_U64(test, plan->gate.control_index, 4);
    CHECK_EQ_U64(test, plan->gate.screen_index, 0);
    CHECK_EQ_U64(test, plan->gate.wait_ms, 15000);
    CHECK_EQ_U64(test, plan->readback_count, 1);
    CHECK_EQ_U64(test, plan->readbacks[0].screen_index, 1);
    CHECK_EQ_U64(test, plan->readbacks[0].control_index, 0);
}

static void deskplan_test_example_parses_all_fields(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_REFUSED_SYNTAX, 99, 99};
    core_str_t input = {deskplan_example_text, deskplan_example_len};
    CHECK_EQ_U64(test, deskplan_parse(input, &plan_one, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, err.reason, DESKPLAN_OK);
    CHECK_EQ_U64(test, err.line, 0);
    CHECK_EQ_U64(test, err.column, 0);
    deskplan_check_example_head(test, &plan_one);
    deskplan_check_example_ctrls(test, &plan_one);
    deskplan_check_example_tail(test, &plan_one);
}

static void deskplan_test_example_roundtrip_and_drop(ctest_t *test) {
    deskplan_check_roundtrip(test, deskplan_example_text, deskplan_example_len);
    deskplan_check_roundtrip(test, deskplan_minimal_create, deskplan_minimal_create_len);
    deskplan_check_roundtrip(test, deskplan_minimal_prepare, deskplan_minimal_prepare_len);
    deskplan_check_roundtrip(test, deskplan_minimal_submit, deskplan_minimal_submit_len);
    deskplan_check_roundtrip(test, deskplan_minimal_check_live, deskplan_minimal_check_live_len);
    deskplan_check_roundtrip(test, deskplan_minimal_check_signed, deskplan_minimal_check_signed_len);
    memcpy(copy_room, deskplan_minimal_create, deskplan_minimal_create_len);
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    CHECK_EQ_U64(test, deskplan_parse((core_str_t){copy_room, deskplan_minimal_create_len}, &plan_one, &err), DESKPLAN_OK);
    memset(copy_room, 'X', deskplan_minimal_create_len);
    core_buf_t out;
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK_EQ_U64(test, deskplan_write(&plan_one, &out), DESKPLAN_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), deskplan_minimal_create, deskplan_minimal_create_len);
}

static void deskplan_test_cyrillic_names_roundtrip(ctest_t *test) {
    core_buf_t src;
    CHECK(test, core_buf_init(&src, copy_room, sizeof copy_room));
    deskplan_put_line(&src, "deskplan cyr_plan submit 2");
    deskplan_put_line(&src, "host form.test.example");
    deskplan_put_line(&src, "start https://form.test.example/new");
    deskplan_put_line(&src, "signed_in text \"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4 \xD0\xBA\xD0\xB0\xD0\xBA \xD0\xBA\xD0\xBB\xD1\x83\xD0\xB1\"");
    deskplan_put_line(&src, "control title entry \"\xD0\x97\xD0\xB0\xD0\xB3\xD0\xBE\xD0\xBB\xD0\xBE\xD0\xB2\xD0\xBE\xD0\xBA\"");
    deskplan_put_line(&src, "control kind combo \"\xD0\x9A\xD0\xB0\xD1\x82\xD0\xB5\xD0\xB3\xD0\xBE\xD1\x80\xD0\xB8\xD1\x8F\"");
    deskplan_put_line(&src, "control send button \"\xD0\x9E\xD0\xBF\xD1\x83\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x82\xD1\x8C\"");
    deskplan_put_line(&src, "screen form /new title kind send");
    deskplan_put_line(&src, "step open form 1000");
    deskplan_put_line(&src, "step type title title");
    deskplan_put_line(&src, "step select kind \"\xD0\x92\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80\xD0\xB8\xD0\xBD\xD0\xBA\xD0\xB0\"");
    deskplan_put_line(&src, "compare title title");
    deskplan_put_line(&src, "money total text \"\xD0\x98\xD1\x82\xD0\xBE\xD0\xB3\xD0\xBE\"");
    deskplan_put_line(&src, "money limit approved");
    deskplan_put_line(&src, "gate send form 5000");
    deskplan_put_line(&src, "readback form title");
    deskplan_check_roundtrip(test, core_buf_str(&src).ptr, core_buf_len(&src));
    CHECK_EQ_STR(test, plan_one.controls[0].text, "\xD0\x97\xD0\xB0\xD0\xB3\xD0\xBE\xD0\xBB\xD0\xBE\xD0\xB2\xD0\xBE\xD0\xBA");
    CHECK_EQ_U64(test, plan_one.controls[0].text_len, 18);
}

static void deskplan_put_change_head(core_buf_t *src) {
    deskplan_put_line(src, "deskplan full_set change 2");
    deskplan_put_line(src, "host sub.media.test.example");
    deskplan_put_line(src, "host *.media.test.example");
    deskplan_put_line(src, "start http://sub.media.test.example/edit");
    deskplan_put_line(src, "signed_in text \"Member\"");
    deskplan_put_line(src, "control title entry \"Title\"");
    deskplan_put_line(src, "control note entry \"Note\"");
    deskplan_put_line(src, "control kind combo \"Kind\"");
    deskplan_put_line(src, "control agree checkbox \"Agree\"");
    deskplan_put_line(src, "control choice radio \"Choice\"");
    deskplan_put_line(src, "control pic button \"Photo\"");
    deskplan_put_line(src, "control next button \"Next\"");
    deskplan_put_line(src, "control save link \"Save\"");
    deskplan_put_line(src, "screen form /edit title note kind agree choice pic next save");
}

static void deskplan_test_all_steps_and_closed_sets(ctest_t *test) {
    core_buf_t src;
    CHECK(test, core_buf_init(&src, copy_room, sizeof copy_room));
    deskplan_put_change_head(&src);
    deskplan_put_line(&src, "step open form 500");
    deskplan_put_line(&src, "step click next");
    deskplan_put_line(&src, "step click choice");
    deskplan_put_line(&src, "step check choice");
    deskplan_put_line(&src, "step type title title");
    deskplan_put_line(&src, "step type note event_url");
    deskplan_put_line(&src, "step key Tab");
    deskplan_put_line(&src, "step select kind \"Concert\"");
    deskplan_put_line(&src, "step check agree");
    deskplan_put_line(&src, "step upload pic image_4 \"cover.png\"");
    deskplan_put_line(&src, "step scroll title");
    deskplan_put_line(&src, "step wait 250");
    deskplan_put_line(&src, "compare title title");
    deskplan_put_line(&src, "compare note event_url");
    deskplan_put_line(&src, "gate save form 1000");
    deskplan_put_line(&src, "readback form title");
    deskplan_check_roundtrip(test, core_buf_str(&src).ptr, core_buf_len(&src));
    CHECK_EQ_U64(test, plan_one.start.scheme, DESKPLAN_SCHEME_HTTP);
    CHECK_EQ_U64(test, plan_one.job, DESKPLAN_JOB_CHANGE);
}

static void deskplan_test_delete_job_and_http_subhost(ctest_t *test) {
    core_buf_t src;
    CHECK(test, core_buf_init(&src, copy_room, sizeof copy_room));
    deskplan_put_line(&src, "deskplan del_plan delete 2");
    deskplan_put_line(&src, "host a.test.example");
    deskplan_put_line(&src, "start http://a.test.example/item/1");
    deskplan_put_line(&src, "signed_in text \"Signed in\"");
    deskplan_put_line(&src, "control drop button \"Delete\"");
    deskplan_put_line(&src, "screen item /item/ drop");
    deskplan_put_line(&src, "step open item 0");
    deskplan_put_line(&src, "gate drop item 0");
    deskplan_put_line(&src, "readback item drop");
    deskplan_check_roundtrip(test, core_buf_str(&src).ptr, core_buf_len(&src));
    CHECK_EQ_U64(test, plan_one.job, DESKPLAN_JOB_DELETE);
    CHECK_EQ_U64(test, plan_one.start.scheme, DESKPLAN_SCHEME_HTTP);
}

static void deskplan_put_all_sets_head(core_buf_t *src) {
    deskplan_put_line(src, "deskplan all_sets create 2");
    deskplan_put_line(src, "host form.test.example");
    deskplan_put_line(src, "start https://form.test.example/new");
    deskplan_put_line(src, "signed_in text \"Ok\"");
    deskplan_put_line(src, "control box entry \"Box\"");
    deskplan_put_line(src, "control pic button \"Pic\"");
    deskplan_put_line(src, "control send button \"Go\"");
    deskplan_put_line(src, "screen form /new box pic send");
    deskplan_put_line(src, "step open form 0");
    deskplan_put_line(src, "step type box short_text");
    deskplan_put_line(src, "step type box body_text");
    deskplan_put_line(src, "step type box event_date");
    deskplan_put_line(src, "step type box event_time");
    deskplan_put_line(src, "step type box lineup");
    deskplan_put_line(src, "step type box dress_code");
    deskplan_put_line(src, "step type box ticket_note");
}

static void deskplan_test_all_fields_media_and_keys(ctest_t *test) {
    core_buf_t src;
    CHECK(test, core_buf_init(&src, copy_room, sizeof copy_room));
    deskplan_put_all_sets_head(&src);
    deskplan_put_line(&src, "step upload pic image_2 \"a.png\"");
    deskplan_put_line(&src, "step upload pic image_3 \"b.png\"");
    deskplan_put_line(&src, "step key Shift+Tab");
    deskplan_put_line(&src, "step key Escape");
    deskplan_put_line(&src, "step key Backspace");
    deskplan_put_line(&src, "step key ArrowDown");
    deskplan_put_line(&src, "step key ArrowUp");
    deskplan_put_line(&src, "compare box short_text");
    deskplan_put_line(&src, "compare box body_text");
    deskplan_put_line(&src, "compare box event_date");
    deskplan_put_line(&src, "compare box event_time");
    deskplan_put_line(&src, "compare box lineup");
    deskplan_put_line(&src, "compare box dress_code");
    deskplan_put_line(&src, "compare box ticket_note");
    deskplan_put_line(&src, "gate send form 0");
    deskplan_put_line(&src, "readback form box");
    deskplan_check_roundtrip(test, core_buf_str(&src).ptr, core_buf_len(&src));
}

CTEST_SUITE("deskplan_example",
            {"example_parses_all_fields", deskplan_test_example_parses_all_fields},
            {"example_roundtrip_and_drop", deskplan_test_example_roundtrip_and_drop},
            {"cyrillic_names_roundtrip", deskplan_test_cyrillic_names_roundtrip},
            {"all_steps_and_closed_sets", deskplan_test_all_steps_and_closed_sets},
            {"delete_job_and_http_subhost", deskplan_test_delete_job_and_http_subhost},
            {"all_fields_media_and_keys", deskplan_test_all_fields_media_and_keys})
