#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/desk/work/verify_question/verify_question.h"

static char verify_question_object_buffer[1024];
static char verify_question_object_joined[1024];
static unsigned char verify_question_object_arena[4096];

static const char verify_question_expected_session_alive[] =
    "{\"question\":\"session_alive\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"rule\":\"Answer the session_alive question with one JSON object {\\\"answer\\\":\\\"yes\\\"} "
    "or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_no_blocker[] =
    "{\"question\":\"no_blocker\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"rule\":\"Answer the no_blocker question with one JSON object {\\\"answer\\\":\\\"yes\\\"} or "
    "{\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_screen_matches[] =
    "{\"question\":\"screen_matches\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"rule\":\"Answer the screen_matches question with one JSON object {\\\"answer\\\":\\\"yes\\\"} "
    "or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_locate_control[] =
    "{\"question\":\"locate_control\",\"region\":[240,660,160,44],\"answers\":[\"point\"],"
    "\"label\":\"Publish\",\"rule\":\"Answer the locate_control question with one JSON object "
    "{\\\"answer\\\":\\\"point\\\",\\\"x\\\":<x>,\\\"y\\\":<y>} and nothing else.\"}";

static const char verify_question_expected_preview_matches[] =
    "{\"question\":\"preview_matches\",\"region\":[160,120,960,520],\"answers\":[\"yes\",\"no\"],"
    "\"field\":\"title\",\"text\":\"\",\"rule\":\"Answer the preview_matches question with one JSON "
    "object {\\\"answer\\\":\\\"yes\\\"} or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_submit_ready[] =
    "{\"question\":\"submit_ready\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"rule\":\"Answer the submit_ready question with one JSON object {\\\"answer\\\":\\\"yes\\\"} "
    "or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_readback_outcome[] =
    "{\"question\":\"readback_outcome\",\"region\":[0,0,1280,800],\"answers\":[\"present\",\"absent\","
    "\"ambiguous\"],\"rule\":\"Answer the readback_outcome question with one JSON object "
    "{\\\"answer\\\":\\\"present\\\"}, {\\\"answer\\\":\\\"absent\\\"} or {\\\"answer\\\":\\\"ambiguous\\\"} and "
    "nothing else.\"}";

static const char verify_question_expected_choose_next_step[] =
    "{\"question\":\"choose_next_step\",\"region\":[0,0,1280,800],\"answers\":[\"step\"],\"steps\":[1,"
    "3,7,64],\"rule\":\"Answer the choose_next_step question with one JSON object "
    "{\\\"answer\\\":\\\"step\\\",\\\"id\\\":<id>} using only a listed step id and nothing else.\"}";

static const char verify_question_expected_preview_prefix[] =
    "{\"question\":\"preview_matches\",\"region\":[160,120,960,520],\"answers\":[\"yes\",\"no\"],"
    "\"field\":\"title\",\"text\":\"";

static const char verify_question_expected_preview_suffix[] =
    "\",\"rule\":\"Answer the preview_matches question with one JSON object "
    "{\\\"answer\\\":\\\"yes\\\"} or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char verify_question_expected_hostile_label[] =
    "{\"question\":\"locate_control\",\"region\":[240,660,160,44],\"answers\":[\"point\"],"
    "\"label\":\"a\\\"b\\\\c\\u000a{{ALPHA_TOKEN}}\",\"rule\":\"Answer the locate_control question "
    "with one JSON object {\\\"answer\\\":\\\"point\\\",\\\"x\\\":<x>,\\\"y\\\":<y>} and nothing else.\"}";

static const char *const verify_question_field_snippets[] = {
    "\"field\":\"title\",\"text\":\"",
    "\"field\":\"short_text\",\"text\":\"",
    "\"field\":\"body_text\",\"text\":\"",
    "\"field\":\"event_date\",\"text\":\"",
    "\"field\":\"event_time\",\"text\":\"",
    "\"field\":\"lineup\",\"text\":\"",
    "\"field\":\"dress_code\",\"text\":\"",
    "\"field\":\"ticket_note\",\"text\":\"",
    "\"field\":\"event_url\",\"text\":\"",
    "\"field\":\"image_count\",\"text\":\""
};

static bool verify_question_object_expect(uint8_t question_id, const playbook_rect_t *region,
                                          const verify_question_target *target, const char *expected) {
    verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
    size_t expected_bytes = strlen(expected);
    verify_question_rc result = verify_question_build(question_id, region, target, &out);
    if (result != 0 || out.prefix_bytes != expected_bytes || out.suffix_bytes != 0u) return false;
    return memcmp(verify_question_object_buffer, expected, expected_bytes) == 0;
}

static bool verify_question_object_contains(core_str_t hay, const char *needle) {
    size_t needle_bytes = strlen(needle);
    if (needle_bytes == 0u || needle_bytes > hay.len) return false;
    for (size_t index = 0u; index + needle_bytes <= hay.len; index++) {
        if (memcmp(hay.ptr + index, needle, needle_bytes) == 0) return true;
    }
    return false;
}

static bool verify_question_object_has_text(core_str_t json, core_str_t want) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *value;
    core_str_t text;
    if (!core_arena_init(&arena, verify_question_object_arena, sizeof verify_question_object_arena)) return false;
    if (json_parse(&arena, json, NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
    if (json_type(root) != JSON_OBJECT) return false;
    value = json_obj_get(root, core_str_from_cstr("text"));
    if (!json_get_str(value, &text)) return false;
    return core_str_eq(text, want);
}

static void t_verify_question_session_alive_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    CHECK(test, verify_question_object_expect(1u, &region, NULL, verify_question_expected_session_alive));
}

static void t_verify_question_no_blocker_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    CHECK(test, verify_question_object_expect(2u, &region, NULL, verify_question_expected_no_blocker));
}

static void t_verify_question_screen_matches_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    CHECK(test, verify_question_object_expect(3u, &region, NULL, verify_question_expected_screen_matches));
}

static void t_verify_question_locate_control_object_bytes(ctest_t *test) {
    playbook_rect_t region = {240u, 660u, 160u, 44u};
    verify_question_target target = {0};
    target.label = core_str_from_cstr("Publish");
    CHECK(test, verify_question_object_expect(4u, &region, &target, verify_question_expected_locate_control));
}

static void t_verify_question_preview_matches_prefix_and_suffix_bytes(ctest_t *test) {
    playbook_rect_t region = {160u, 120u, 960u, 520u};
    verify_question_target target = {0};
    verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
    size_t prefix_bytes = sizeof verify_question_expected_preview_prefix - 1u;
    size_t suffix_bytes = sizeof verify_question_expected_preview_suffix - 1u;
    target.field_code = 1u;
    CHECK_EQ_U64(test, verify_question_build(5u, &region, &target, &out), 0);
    CHECK_EQ_U64(test, out.prefix_bytes, 104);
    CHECK_EQ_U64(test, out.suffix_bytes, 130);
    CHECK(test, out.prefix_bytes == prefix_bytes);
    CHECK(test, out.suffix_bytes == suffix_bytes);
    CHECK(test, memcmp(verify_question_object_buffer, verify_question_expected_preview_prefix, prefix_bytes) == 0);
    CHECK(test, memcmp(verify_question_object_buffer + out.prefix_bytes, verify_question_expected_preview_suffix, suffix_bytes) == 0);
    CHECK(test, memcmp(verify_question_object_buffer, verify_question_expected_preview_matches,
                       sizeof verify_question_expected_preview_matches - 1u) == 0);
}

static void t_verify_question_submit_ready_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    CHECK(test, verify_question_object_expect(6u, &region, NULL, verify_question_expected_submit_ready));
}

static void t_verify_question_readback_outcome_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    CHECK(test, verify_question_object_expect(7u, &region, NULL, verify_question_expected_readback_outcome));
}

static void t_verify_question_choose_next_step_object_bytes(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    uint8_t ids[4] = {1u, 3u, 7u, 64u};
    verify_question_target target = {0};
    target.step_ids = ids;
    target.step_count = 4u;
    CHECK(test, verify_question_object_expect(8u, &region, &target, verify_question_expected_choose_next_step));
}

static void t_verify_question_locate_control_label_escapes_hostile_bytes(ctest_t *test) {
    static const char hostile_label[] = "a\"b\\c\n{{ALPHA_TOKEN}}";
    playbook_rect_t region = {240u, 660u, 160u, 44u};
    verify_question_target target = {0};
    target.label = (core_str_t){hostile_label, sizeof hostile_label - 1u};
    CHECK(test, verify_question_object_expect(4u, &region, &target, verify_question_expected_hostile_label));
}

static void t_verify_question_preview_matches_spliced_hostile_text_is_json_object(ctest_t *test) {
    static const char hostile_bytes[] = "a\"b\\c\n{{ALPHA_TOKEN}}";
    static const char escaped_bytes[] = "a\\\"b\\\\c\\u000a{{ALPHA_TOKEN}}";
    playbook_rect_t region = {160u, 120u, 960u, 520u};
    verify_question_target target = {0};
    verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
    size_t escaped_bytes_len = sizeof escaped_bytes - 1u;
    size_t prefix_bytes;
    size_t suffix_bytes;
    size_t total_bytes;
    target.field_code = 1u;
    CHECK_EQ_U64(test, verify_question_build(5u, &region, &target, &out), 0);
    CHECK_EQ_U64(test, out.prefix_bytes, 104);
    CHECK_EQ_U64(test, out.suffix_bytes, 130);
    prefix_bytes = out.prefix_bytes;
    suffix_bytes = out.suffix_bytes;
    total_bytes = prefix_bytes + escaped_bytes_len + suffix_bytes;
    CHECK_EQ_U64(test, total_bytes, 262);
    memcpy(verify_question_object_joined, verify_question_object_buffer, prefix_bytes);
    memcpy(verify_question_object_joined + prefix_bytes, escaped_bytes, escaped_bytes_len);
    memcpy(verify_question_object_joined + prefix_bytes + escaped_bytes_len,
           verify_question_object_buffer + prefix_bytes, suffix_bytes);
    CHECK(test, verify_question_object_has_text((core_str_t){verify_question_object_joined, total_bytes},
                                                (core_str_t){hostile_bytes, sizeof hostile_bytes - 1u}));
}

static void t_verify_question_preview_matches_maps_every_approved_field_code(ctest_t *test) {
    playbook_rect_t region = {160u, 120u, 960u, 520u};
    for (size_t index = 0u; index < 10u; index++) {
        verify_question_target target = {0};
        verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
        target.field_code = (uint8_t)(index + 1u);
        CHECK_EQ_U64(test, verify_question_build(5u, &region, &target, &out), 0);
        CHECK(test, verify_question_object_contains((core_str_t){verify_question_object_buffer, out.prefix_bytes},
                                                    verify_question_field_snippets[index]));
    }
}

static void t_verify_question_accepts_64_byte_label(ctest_t *test) {
    char label[64];
    playbook_rect_t region = {240u, 660u, 160u, 44u};
    verify_question_target target = {0};
    verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
    memset(label, 'A', sizeof label);
    target.label = (core_str_t){label, sizeof label};
    CHECK_EQ_U64(test, verify_question_build(4u, &region, &target, &out), 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
    CHECK(test, out.prefix_bytes > 0u);
}

static void t_verify_question_accepts_64_step_ids(ctest_t *test) {
    uint8_t ids[64];
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    verify_question_target target = {0};
    verify_question_output out = {verify_question_object_buffer, sizeof verify_question_object_buffer, 0u, 0u};
    for (uint8_t index = 0u; index < 64u; index++) ids[index] = (uint8_t)(index + 1u);
    target.step_ids = ids;
    target.step_count = 64u;
    CHECK_EQ_U64(test, verify_question_build(8u, &region, &target, &out), 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
    CHECK(test, out.prefix_bytes > 0u);
}

static void t_verify_question_output_buffer_at_exact_size_is_accepted(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    playbook_rect_t preview_region = {160u, 120u, 960u, 520u};
    verify_question_target preview_target = {0};
    verify_question_output out = {verify_question_object_buffer, 203u, 0u, 0u};
    CHECK_EQ_U64(test, verify_question_build(3u, &region, NULL, &out), 0);
    CHECK_EQ_U64(test, out.prefix_bytes, 203);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
    CHECK(test, verify_question_object_buffer[202] == '}');
    preview_target.field_code = 1u;
    out.capacity = 234u;
    out.prefix_bytes = 0u;
    out.suffix_bytes = 0u;
    CHECK_EQ_U64(test, verify_question_build(5u, &preview_region, &preview_target, &out), 0);
    CHECK_EQ_U64(test, out.prefix_bytes, 104);
    CHECK_EQ_U64(test, out.suffix_bytes, 130);
    CHECK(test, verify_question_object_buffer[233] == '}');
}

static void t_verify_question_output_buffer_one_byte_short_is_refused(ctest_t *test) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    playbook_rect_t preview_region = {160u, 120u, 960u, 520u};
    verify_question_target preview_target = {0};
    verify_question_output out = {verify_question_object_buffer, 202u, 99u, 88u};
    CHECK_EQ_U64(test, verify_question_build(3u, &region, NULL, &out), 7);
    CHECK_EQ_U64(test, out.prefix_bytes, 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
    preview_target.field_code = 1u;
    out.capacity = 233u;
    out.prefix_bytes = 99u;
    out.suffix_bytes = 88u;
    CHECK_EQ_U64(test, verify_question_build(5u, &preview_region, &preview_target, &out), 7);
    CHECK_EQ_U64(test, out.prefix_bytes, 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
}

CTEST_SUITE("verify_question_object",
    {"session_alive_object_bytes", t_verify_question_session_alive_object_bytes},
    {"no_blocker_object_bytes", t_verify_question_no_blocker_object_bytes},
    {"screen_matches_object_bytes", t_verify_question_screen_matches_object_bytes},
    {"locate_control_object_bytes", t_verify_question_locate_control_object_bytes},
    {"preview_matches_prefix_and_suffix_bytes", t_verify_question_preview_matches_prefix_and_suffix_bytes},
    {"submit_ready_object_bytes", t_verify_question_submit_ready_object_bytes},
    {"readback_outcome_object_bytes", t_verify_question_readback_outcome_object_bytes},
    {"choose_next_step_object_bytes", t_verify_question_choose_next_step_object_bytes},
    {"locate_control_label_escapes_hostile_bytes", t_verify_question_locate_control_label_escapes_hostile_bytes},
    {"preview_matches_spliced_hostile_text_is_json_object",
     t_verify_question_preview_matches_spliced_hostile_text_is_json_object},
    {"preview_matches_maps_every_approved_field_code", t_verify_question_preview_matches_maps_every_approved_field_code},
    {"accepts_64_byte_label", t_verify_question_accepts_64_byte_label},
    {"accepts_64_step_ids", t_verify_question_accepts_64_step_ids},
    {"output_buffer_at_exact_size_is_accepted", t_verify_question_output_buffer_at_exact_size_is_accepted},
    {"output_buffer_one_byte_short_is_refused", t_verify_question_output_buffer_one_byte_short_is_refused})
