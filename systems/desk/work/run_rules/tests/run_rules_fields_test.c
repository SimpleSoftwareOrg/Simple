#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_rules/run_rules.h"

static void run_rules_test_fields_make_step(work_step *step, uint8_t kind, const char *text_ref) {
    size_t length;
    memset(step, 0, sizeof *step);
    step->kind = kind;
    if (text_ref == NULL) return;
    length = strlen(text_ref);
    if (length > WORK_NAME_BYTES) length = WORK_NAME_BYTES;
    memcpy(step->text_ref, text_ref, length);
}

static void t_run_rules_key_chord_closed_key_table(ctest_t *test) {
    static const uint16_t allowed_keys[7] = {48u, 49u, 50u, 51u, 52u, 54u, 55u};
    for (uint32_t index = 0u; index < 7u; index++) {
        CHECK_EQ_U64(test, run_key_chord_allowed(allowed_keys[index], 0u), 1);
    }
    CHECK_EQ_U64(test, run_key_chord_allowed(48u, 0u), 1);
    CHECK_EQ_U64(test, run_key_chord_allowed(55u, 0u), 1);
    CHECK_EQ_U64(test, run_key_chord_allowed(47u, 0u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(53u, 0u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(56u, 0u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(0u, 0u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(65535u, 0u), 0);
}

static void t_run_rules_key_chord_shift_tab_only(ctest_t *test) {
    static const uint16_t other_keys[6] = {48u, 49u, 51u, 52u, 54u, 55u};
    CHECK_EQ_U64(test, run_key_chord_allowed(50u, 1u), 1);
    for (uint32_t index = 0u; index < 6u; index++) {
        CHECK_EQ_U64(test, run_key_chord_allowed(other_keys[index], 1u), 0);
    }
    CHECK_EQ_U64(test, run_key_chord_allowed(50u, 2u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(50u, 3u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(50u, 15u), 0);
    CHECK_EQ_U64(test, run_key_chord_allowed(50u, 255u), 0);
}

static void t_run_rules_field_codes_closed_table(ctest_t *test) {
    static const char *const names[13] = {
        "title", "short_text", "body_text", "event_date", "event_time", "lineup", "dress_code",
        "ticket_note", "event_url", "image_1", "image_2", "image_3", "image_4"};
    static const uint8_t codes[13] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 10u, 10u, 10u};
    char full[WORK_NAME_BYTES];
    for (uint32_t index = 0u; index < 13u; index++) {
        CHECK_EQ_U64(test, run_field_code_for_ref(names[index]), codes[index]);
    }
    CHECK_EQ_U64(test, run_field_code_for_ref("title"), 1);
    CHECK_EQ_U64(test, run_field_code_for_ref("image_4"), 10);
    CHECK_EQ_U64(test, run_field_code_for_ref("image_5"), 0);
    CHECK_EQ_U64(test, run_field_code_for_ref("image_0"), 0);
    CHECK_EQ_U64(test, run_field_code_for_ref(""), 0);
    CHECK_EQ_U64(test, run_field_code_for_ref("Title"), 0);
    CHECK_EQ_U64(test, run_field_code_for_ref("short_textx"), 0);
    memset(full, 'x', sizeof full);
    CHECK_EQ_U64(test, run_field_code_for_ref(full), 0);
}

static void t_run_rules_ref_allowed_type_fields(ctest_t *test) {
    static const char *const names[9] = {
        "title", "short_text", "body_text", "event_date", "event_time",
        "lineup", "dress_code", "ticket_note", "event_url"};
    for (uint32_t index = 0u; index < 9u; index++) {
        CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, names[index]), 1);
    }
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, "title"), 1);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, "event_url"), 1);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, "image_1"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, "image_4"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, "image_5"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_TYPE, ""), 0);
}

static void t_run_rules_ref_allowed_upload_slots(ctest_t *test) {
    static const char *const slots[4] = {"image_1", "image_2", "image_3", "image_4"};
    for (uint32_t index = 0u; index < 4u; index++) {
        CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, slots[index]), 1);
    }
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, "image_1"), 1);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, "image_4"), 1);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, "image_0"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, "image_5"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_UPLOAD, "title"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_MOVE, "title"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_CLICK, "title"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_KEY, "title"), 0);
    CHECK_EQ_U64(test, run_ref_allowed(WORK_STEP_WAIT, "image_1"), 0);
}

static void t_run_rules_media_slot_closed_table(ctest_t *test) {
    static const char *const refused[8] = {
        "image_0", "image_5", "image_", "image_10", "Image_1", "image_1x", "", "image_1_image_2"};
    CHECK_EQ_U64(test, run_media_slot_idx("image_1"), 0);
    CHECK_EQ_U64(test, run_media_slot_idx("image_2"), 1);
    CHECK_EQ_U64(test, run_media_slot_idx("image_3"), 2);
    CHECK_EQ_U64(test, run_media_slot_idx("image_4"), 3);
    for (uint32_t index = 0u; index < 8u; index++) {
        CHECK_EQ_U64(test, run_media_slot_idx(refused[index]), 255);
    }
}

static void t_run_rules_write_media_path_slots(ctest_t *test) {
    static const char *const paths[4] = {
        "/media/image_1", "/media/image_2", "/media/image_3", "/media/image_4"};
    unsigned char tail[32];
    for (uint8_t slot_index = 0u; slot_index < 4u; slot_index++) {
        memset(tail, 0xee, sizeof tail);
        run_write_media_path(tail, "/media", 6u, slot_index);
        CHECK_EQ_MEM(test, tail, 14, paths[slot_index], 14);
        CHECK_EQ_U64(test, tail[14], 0xee);
    }
    memset(tail, 0xee, sizeof tail);
    run_write_media_path(tail, "/", 1u, 2u);
    CHECK_EQ_MEM(test, tail, 8, "/image_3", 8);
    CHECK_EQ_U64(test, tail[8], 0xee);
    memset(tail, 0xee, sizeof tail);
    run_write_media_path(tail, "/a", 2u, 0u);
    CHECK_EQ_MEM(test, tail, 10, "/a/image_1", 10);
}

static void t_run_rules_media_dir_accepts_edges(ctest_t *test) {
    unsigned char longest[128];
    static const unsigned char root[1] = {'/'};
    static const unsigned char media[6] = {'/', 'm', 'e', 'd', 'i', 'a'};
    static const unsigned char spaced[4] = {'/', 'a', ' ', 'b'};
    static const unsigned char dotted[4] = {'/', 'a', '.', 'b'};
    CHECK_EQ_U64(test, run_media_dir_valid(root, 1u), 1);
    CHECK_EQ_U64(test, run_media_dir_valid(media, 6u), 1);
    CHECK_EQ_U64(test, run_media_dir_valid(spaced, 4u), 1);
    CHECK_EQ_U64(test, run_media_dir_valid(dotted, 4u), 1);
    memset(longest, 'a', sizeof longest);
    longest[0] = '/';
    CHECK_EQ_U64(test, run_media_dir_valid(longest, 128u), 1);
}

static void t_run_rules_media_dir_refuses_neighbours(ctest_t *test) {
    unsigned char too_long[129];
    static const unsigned char relative[5] = {'m', 'e', 'd', 'i', 'a'};
    static const unsigned char trailing[7] = {'/', 'm', 'e', 'd', 'i', 'a', '/'};
    static const unsigned char low_control[3] = {'/', 'a', 0x1fu};
    static const unsigned char high_control[3] = {'/', 'a', 0x7fu};
    static const unsigned char zero_byte[4] = {'/', 'a', 0x00u, 'b'};
    static const unsigned char parent[3] = {'/', '.', '.'};
    static const unsigned char inner_parent[6] = {'/', 'a', '.', '.', '/', 'b'};
    static const unsigned char trailing_parent[4] = {'/', 'a', '.', '.'};
    static const unsigned char triple_parent[4] = {'/', '.', '.', '.'};
    CHECK_EQ_U64(test, run_media_dir_valid(NULL, 5u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(relative, 0u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(relative, 5u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(trailing, 7u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(low_control, 3u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(high_control, 3u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(zero_byte, 4u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(parent, 3u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(inner_parent, 6u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(trailing_parent, 4u), 0);
    CHECK_EQ_U64(test, run_media_dir_valid(triple_parent, 4u), 0);
    memset(too_long, 'a', sizeof too_long);
    too_long[0] = '/';
    CHECK_EQ_U64(test, run_media_dir_valid(too_long, 129u), 0);
}

static void t_run_rules_cstr_len_stops_at_limit_and_nul(ctest_t *test) {
    static const char text[8] = "abc";
    static const char full[3] = {'a', 'b', 'c'};
    static const char empty[5] = "\0abc";
    CHECK_EQ_U64(test, run_cstr_len(text, 8), 3);
    CHECK_EQ_U64(test, run_cstr_len(text, 2), 2);
    CHECK_EQ_U64(test, run_cstr_len(text, 0), 0);
    CHECK_EQ_U64(test, run_cstr_len(full, 3), 3);
    CHECK_EQ_U64(test, run_cstr_len(empty, 5), 0);
}

static void t_run_rules_u16_of_bounds(ctest_t *test) {
    CHECK_EQ_U64(test, run_u16_of(0), 0);
    CHECK_EQ_U64(test, run_u16_of(1), 1);
    CHECK_EQ_U64(test, run_u16_of(255), 255);
    CHECK_EQ_U64(test, run_u16_of(65534), 65534);
    CHECK_EQ_U64(test, run_u16_of(65535), 65535);
    CHECK_EQ_U64(test, run_u16_of(65536), 0);
    CHECK_EQ_U64(test, run_u16_of(65537), 0);
    CHECK_EQ_U64(test, run_u16_of(4294967295u), 0);
}

static void t_run_rules_mods_entries_accepts_and_refuses(ctest_t *test) {
    static work_step steps[4];
    uint8_t mods[4] = {1u, 0u, 0u, 0u};
    run_rules_test_fields_make_step(&steps[0], WORK_STEP_KEY, NULL);
    steps[0].key_code = RUN_RULES_KEY_TAB;
    run_rules_test_fields_make_step(&steps[1], WORK_STEP_CLICK, NULL);
    run_rules_test_fields_make_step(&steps[2], WORK_STEP_KEY, NULL);
    steps[2].key_code = RUN_RULES_KEY_ENTER;
    run_rules_test_fields_make_step(&steps[3], WORK_STEP_KEY, NULL);
    steps[3].key_code = RUN_RULES_KEY_SPACE;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 1);
    mods[0] = 0u;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 1);
    mods[2] = 1u;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 0);
    mods[2] = 0u;
    mods[1] = 1u;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 0);
    mods[1] = 0u;
    mods[0] = 2u;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 0);
    mods[0] = 15u;
    CHECK_EQ_U64(test, run_mods_entries_ok(steps, mods, 4u), 0);
}

CTEST_SUITE("run_rules_fields",
            {"key_chord_closed_key_table", t_run_rules_key_chord_closed_key_table},
            {"key_chord_shift_tab_only", t_run_rules_key_chord_shift_tab_only},
            {"field_codes_closed_table", t_run_rules_field_codes_closed_table},
            {"ref_allowed_type_fields", t_run_rules_ref_allowed_type_fields},
            {"ref_allowed_upload_slots", t_run_rules_ref_allowed_upload_slots},
            {"media_slot_closed_table", t_run_rules_media_slot_closed_table},
            {"write_media_path_slots", t_run_rules_write_media_path_slots},
            {"media_dir_accepts_edges", t_run_rules_media_dir_accepts_edges},
            {"media_dir_refuses_neighbours", t_run_rules_media_dir_refuses_neighbours},
            {"cstr_len_stops_at_limit_and_nul", t_run_rules_cstr_len_stops_at_limit_and_nul},
            {"u16_of_bounds", t_run_rules_u16_of_bounds},
            {"mods_entries_accepts_and_refuses", t_run_rules_mods_entries_accepts_and_refuses})
