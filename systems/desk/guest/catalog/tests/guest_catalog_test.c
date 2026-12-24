#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

static void t_guest_catalog_pins_limits_and_kinds(ctest_t *test) {
    CHECK_EQ_STR(test, guest_catalog.name, "desk.guest");
    CHECK_EQ_U64(test, guest_catalog.scope, 1);
    CHECK_EQ_U64(test, guest_catalog.entry_count, 57);
    CHECK_EQ_U64(test, GUEST_INPUT_CLICK_WANTED, 4096);
    CHECK_EQ_U64(test, GUEST_INPUT_TYPE_WANTED, 4097);
    CHECK_EQ_U64(test, GUEST_INPUT_KEY_WANTED, 4098);
    CHECK_EQ_U64(test, GUEST_INPUT_POINTER_MOVE, 4099);
    CHECK_EQ_U64(test, GUEST_INPUT_BUTTON, 4100);
    CHECK_EQ_U64(test, GUEST_INPUT_KEY, 4101);
    CHECK_EQ_U64(test, GUEST_INPUT_SENT, 4102);
    CHECK_EQ_U64(test, GUEST_INPUT_FAILED, 4103);
    CHECK_EQ_U64(test, GUEST_INPUT_REFUSED, 4104);
    CHECK_EQ_U64(test, GUEST_INPUT_CAPS_SET, 4105);
    CHECK_EQ_U64(test, GUEST_INPUT_SEED_SET, 4106);
    CHECK_EQ_U64(test, GUEST_INPUT_FRAME_SET, 4107);
    CHECK_EQ_U64(test, GUEST_INPUT_RUN_STARTED, 4108);
    CHECK_EQ_U64(test, GUEST_TEXT_MAX, 2048);
    CHECK_EQ_U64(test, GUEST_KEY_MAX, 75);
    CHECK_EQ_U64(test, GUEST_REFUSE_MAX, 12);
}

static void t_guest_catalog_pins_screen_kinds_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, GUEST_SCREEN_WANTED, 4109);
    CHECK_EQ_U64(test, GUEST_SCREEN_CAPTURED, 4110);
    CHECK_EQ_U64(test, GUEST_SCREEN_FAILED, 4111);
    CHECK_EQ_U64(test, GUEST_SCREEN_FRAME, 4112);
    CHECK_EQ_U64(test, GUEST_SCREEN_REFUSED, 4113);
    CHECK_EQ_U64(test, GUEST_SCREEN_SIZE_SET, 4114);
    CHECK_EQ_U64(test, GUEST_CONSOLE_LOCKED, 4115);
    CHECK_EQ_U64(test, GUEST_CONSOLE_UNLOCKED, 4116);
    CHECK_EQ_U64(test, GUEST_SCREEN_MAX_BYTES, 16777216);
    CHECK_EQ_U64(test, GUEST_SCREEN_FLAG_MAX, 1);
    CHECK_EQ_U64(test, GUEST_FRAME_DIM_MAX, 16384);
    CHECK_EQ_U64(test, GUEST_SCREEN_REFUSE_MAX, 9);
    CHECK_EQ_I64(test, guest_catalog.entries[13]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[14]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[15]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[16]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[17]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[18]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[19]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[20]->border, EV_EXTERNAL);
    CHECK_EQ_U64(test, sizeof(guest_screen_wanted), 8);
    CHECK_EQ_U64(test, sizeof(guest_screen_captured), 48);
    CHECK_EQ_U64(test, sizeof(guest_screen_failed), 8);
    CHECK_EQ_U64(test, sizeof(guest_screen_frame), 64);
    CHECK_EQ_U64(test, sizeof(guest_screen_refused), 8);
    CHECK_EQ_U64(test, sizeof(guest_screen_size_set), 16);
    CHECK_EQ_U64(test, sizeof(guest_console_locked), 8);
    CHECK_EQ_U64(test, sizeof(guest_console_unlocked), 8);
}

static void t_guest_catalog_pins_borders_and_sizes(ctest_t *test) {
    CHECK_EQ_I64(test, guest_catalog.entries[0]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[1]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[3]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[6]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[8]->border, EV_EXTERNAL);
    CHECK_EQ_U64(test, sizeof(guest_input_click_wanted), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_type_wanted), 8);
    CHECK_EQ_U64(test, sizeof(guest_input_key_wanted), 8);
    CHECK_EQ_U64(test, sizeof(guest_input_pointer_move), 24);
    CHECK_EQ_U64(test, sizeof(guest_input_button), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_key), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_sent), 8);
    CHECK_EQ_U64(test, sizeof(guest_input_failed), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_refused), 8);
    CHECK_EQ_U64(test, sizeof(guest_input_caps_set), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_seed_set), 8);
    CHECK_EQ_U64(test, sizeof(guest_input_frame_set), 16);
    CHECK_EQ_U64(test, sizeof(guest_input_run_started), 16);
}

static void t_guest_type_wanted_tail_bounds(ctest_t *test) {
    static unsigned char payload[2060];
    guest_input_type_wanted record = {.text_bytes = 2048};
    memcpy(payload, &record, sizeof record);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_type_wanted_entry, payload, 8 + 2048), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_input_type_wanted_entry, payload, 8 + 2048), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_type_wanted_entry, payload, 8 + 2047), EVCAT_TAIL_MISMATCH);
    record.text_bytes = 2049;
    memcpy(payload, &record, sizeof record);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_type_wanted_entry, payload, 8 + 2049), EVCAT_LONG);
    record.text_bytes = 0;
    memcpy(payload, &record, sizeof record);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_type_wanted_entry, payload, 8), EVCAT_VALID);
}

static void t_guest_output_ranges_checked(ctest_t *test) {
    guest_input_button button = {.button = 1, .pressed = 1};
    guest_input_key key_event = {.key_code = 73, .pressed = 0};
    guest_input_refused refused = {.reason = 12};
    unsigned char raw_button[16];
    unsigned char raw_key[16];
    unsigned char raw_refused[8];
    memcpy(raw_button, &button, sizeof button);
    memcpy(raw_key, &key_event, sizeof key_event);
    memcpy(raw_refused, &refused, sizeof refused);
    CHECK_EQ_I64(test, evcat_values(&guest_input_button_entry, raw_button, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_input_key_entry, raw_key, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_input_refused_entry, raw_refused, 8), EVCAT_VALID);
    button.button = 4;
    key_event.key_code = 0;
    refused.reason = 13;
    memcpy(raw_button, &button, sizeof button);
    memcpy(raw_key, &key_event, sizeof key_event);
    memcpy(raw_refused, &refused, sizeof refused);
    CHECK_EQ_I64(test, evcat_values(&guest_input_button_entry, raw_button, 16), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&guest_input_key_entry, raw_key, 16), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&guest_input_refused_entry, raw_refused, 8), EVCAT_OUT_OF_RANGE);
}

static void t_guest_reserved_bytes_must_be_zero(ctest_t *test) {
    unsigned char raw_frame[16];
    memset(raw_frame, 0, sizeof raw_frame);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_frame_set_entry, raw_frame, 16), EVCAT_VALID);
    raw_frame[15] = 1;
    CHECK_EQ_I64(test, evcat_layout(&guest_input_frame_set_entry, raw_frame, 16), EVCAT_NOT_ZERO);
}

static void t_guest_screen_ranges_checked(ctest_t *test) {
    guest_screen_frame frame = {.byte_len = 1, .width = 1280, .height = 800, .short_lived = 1};
    guest_screen_refused refused = {.reason = 9};
    unsigned char raw_frame[64];
    unsigned char raw_refused[8];
    memcpy(raw_frame, &frame, sizeof frame);
    memcpy(raw_refused, &refused, sizeof refused);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_frame_entry, raw_frame, 64), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_refused_entry, raw_refused, 8), EVCAT_VALID);
    frame.byte_len = 16777216;
    frame.width = 16384;
    frame.height = 16384;
    frame.short_lived = 0;
    memcpy(raw_frame, &frame, sizeof frame);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_frame_entry, raw_frame, 64), EVCAT_VALID);
    frame.byte_len = 16777217;
    memcpy(raw_frame, &frame, sizeof frame);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_frame_entry, raw_frame, 64), EVCAT_OUT_OF_RANGE);
    frame.byte_len = 0;
    memcpy(raw_frame, &frame, sizeof frame);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_frame_entry, raw_frame, 64), EVCAT_OUT_OF_RANGE);
    frame.byte_len = 10;
    frame.short_lived = 2;
    memcpy(raw_frame, &frame, sizeof frame);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_frame_entry, raw_frame, 64), EVCAT_OUT_OF_RANGE);
    refused.reason = 10;
    memcpy(raw_refused, &refused, sizeof refused);
    CHECK_EQ_I64(test, evcat_values(&guest_screen_refused_entry, raw_refused, 8), EVCAT_OUT_OF_RANGE);
}

static void t_guest_console_entries_and_ranges(ctest_t *test) {
    guest_console_stop_requested stop = {.reason = 1, .site_id = 3};
    unsigned char raw_stop[8];
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBED, 4117);
    CHECK_EQ_U64(test, GUEST_CONSOLE_TICK, 4118);
    CHECK_EQ_U64(test, GUEST_CONSOLE_SETTINGS_SET, 4119);
    CHECK_EQ_U64(test, GUEST_CONSOLE_LANDMARK_SET, 4120);
    CHECK_EQ_U64(test, GUEST_CONSOLE_LANDMARK_WANTED, 4121);
    CHECK_EQ_U64(test, GUEST_CONSOLE_LANDMARK_CHECKED, 4122);
    CHECK_EQ_U64(test, GUEST_CONSOLE_STOP_REQUESTED, 4123);
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_DEFAULT, 10);
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_MIN, 2);
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_MAX, 600);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_DEFAULT, 30);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_MIN, 0);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_MAX, 3600);
    CHECK_EQ_U64(test, GUEST_STOP_SIGNIN, 1);
    CHECK_EQ_U64(test, sizeof(guest_console_probed), 16);
    CHECK_EQ_U64(test, sizeof(guest_console_tick), 8);
    CHECK_EQ_U64(test, sizeof(guest_console_settings_set), 16);
    CHECK_EQ_U64(test, sizeof(guest_console_landmark_set), 40);
    CHECK_EQ_U64(test, sizeof(guest_console_landmark_wanted), 48);
    CHECK_EQ_U64(test, sizeof(guest_console_landmark_checked), 16);
    CHECK_EQ_U64(test, sizeof(guest_console_stop_requested), 8);
    memcpy(raw_stop, &stop, sizeof stop);
    CHECK_EQ_I64(test, evcat_values(&guest_console_stop_requested_entry, raw_stop, 8), EVCAT_VALID);
    stop.reason = 2;
    memcpy(raw_stop, &stop, sizeof stop);
    CHECK_EQ_I64(test, evcat_values(&guest_console_stop_requested_entry, raw_stop, 8), EVCAT_OUT_OF_RANGE);
}

static void t_guest_driver_entries_and_ranges(ctest_t *test) {
    guest_input_button button = {.button = 1, .pressed = 1};
    guest_input_key key_event = {.key_code = 73, .pressed = 0};
    unsigned char raw_button[16];
    unsigned char raw_key[16];
    CHECK_EQ_U64(test, GUEST_DRIVER_POINTER_MOVE, 4124);
    CHECK_EQ_U64(test, GUEST_DRIVER_BUTTON, 4125);
    CHECK_EQ_U64(test, GUEST_DRIVER_KEY, 4126);
    CHECK_EQ_U64(test, GUEST_ENTRIES, 56);
    CHECK_EQ_I64(test, guest_catalog.entries[28]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[29]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[30]->border, EV_EXTERNAL);
    memcpy(raw_button, &button, sizeof button);
    memcpy(raw_key, &key_event, sizeof key_event);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_button_entry, raw_button, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_key_entry, raw_key, 16), EVCAT_VALID);
    button.button = 0;
    key_event.key_code = GUEST_KEY_MAX + 1;
    memcpy(raw_button, &button, sizeof button);
    memcpy(raw_key, &key_event, sizeof key_event);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_button_entry, raw_button, 16), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_key_entry, raw_key, 16), EVCAT_OUT_OF_RANGE);
}

static void t_guest_move_wanted_entry_and_layout(ctest_t *test) {
    unsigned char raw_move[16];
    guest_input_move_wanted move = {.pos_x = 640, .pos_y = 400, .site_id = 3};
    CHECK_EQ_U64(test, GUEST_INPUT_MOVE_WANTED, 4127);
    CHECK_EQ_U64(test, sizeof(guest_input_move_wanted), 16);
    CHECK_EQ_U64(test, offsetof(guest_input_move_wanted, pos_y), 4);
    CHECK_EQ_U64(test, offsetof(guest_input_move_wanted, site_id), 8);
    CHECK_EQ_U64(test, offsetof(guest_input_move_wanted, reserved), 10);
    CHECK_EQ_I64(test, guest_catalog.entries[31]->border, EV_EXTERNAL);
    memcpy(raw_move, &move, sizeof move);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_move_wanted_entry, raw_move, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&guest_input_move_wanted_entry, raw_move, 16), EVCAT_VALID);
    raw_move[15] = 1;
    CHECK_EQ_I64(test, evcat_layout(&guest_input_move_wanted_entry, raw_move, 16), EVCAT_NOT_ZERO);
}

static void t_guest_life_and_clock_entries_and_ranges(ctest_t *test) {
    guest_screen_wanted drv_shot = {.step_num = 3, .short_lived = 1};
    unsigned char raw_shot[8];
    CHECK_EQ_U64(test, guest_catalog.library_count, 3);
    CHECK_EQ_U64(test, GUEST_INPUT_DONE, 4128);
    CHECK_EQ_U64(test, GUEST_DRIVER_SCREEN_WANTED, 4129);
    CHECK_EQ_U64(test, GUEST_MONITOR_UP, 4130);
    CHECK_EQ_U64(test, GUEST_MONITOR_DOWN, 4131);
    CHECK_EQ_U64(test, GUEST_VM_EVENT, 4132);
    CHECK_EQ_U64(test, GUEST_CLOCK_TICK, 4133);
    CHECK_EQ_U64(test, GUEST_CLOCK_WAKE, 4134);
    CHECK_EQ_U64(test, GUEST_VM_STOP, 1);
    CHECK_EQ_U64(test, GUEST_VM_SHUTDOWN, 2);
    CHECK_EQ_U64(test, GUEST_VM_RESET, 3);
    CHECK_EQ_U64(test, sizeof(guest_input_done), 8);
    CHECK_EQ_U64(test, sizeof(guest_monitor_up), 8);
    CHECK_EQ_U64(test, sizeof(guest_monitor_down), 16);
    CHECK_EQ_U64(test, sizeof(guest_vm_event), 16);
    memcpy(raw_shot, &drv_shot, sizeof drv_shot);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_screen_wanted_entry, raw_shot, 8), EVCAT_VALID);
    drv_shot.short_lived = 2;
    memcpy(raw_shot, &drv_shot, sizeof drv_shot);
    CHECK_EQ_I64(test, evcat_values(&guest_driver_screen_wanted_entry, raw_shot, 8), EVCAT_OUT_OF_RANGE);
}

static void t_guest_blob_entries_and_layout(ctest_t *test) {
    unsigned char raw_req[48];
    unsigned char raw_key[56];
    guest_input_blob_type_wanted req = {.offset = 10, .length = 12, .key_events = 20, .site_id = 1, .field_code = 1};
    guest_input_blob_key key_ev = {.request_id = 5, .offset = 10, .length = 12, .key_index = 3, .delay_us = 25000};
    CHECK_EQ_U64(test, GUEST_INPUT_BLOB_TYPE_WANTED, 4135);
    CHECK_EQ_U64(test, GUEST_INPUT_BLOB_KEY, 4136);
    CHECK_EQ_U64(test, GUEST_DRIVER_BLOB_KEY, 4137);
    CHECK_EQ_U64(test, sizeof(guest_input_blob_type_wanted), 48);
    CHECK_EQ_U64(test, sizeof(guest_input_blob_key), 56);
    CHECK_EQ_U64(test, GUEST_BLOB_TEXT_MAX, 8192);
    CHECK_EQ_I64(test, guest_catalog.entries[39]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[40]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, guest_catalog.entries[41]->border, EV_EXTERNAL);
    memcpy(raw_req, &req, sizeof req);
    memcpy(raw_key, &key_ev, sizeof key_ev);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_blob_type_wanted_entry, raw_req, 48), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&guest_input_blob_key_entry, raw_key, 56), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&guest_driver_blob_key_entry, raw_key, 56), EVCAT_VALID);
    raw_req[47] = 1;
    CHECK_EQ_I64(test, evcat_layout(&guest_input_blob_type_wanted_entry, raw_req, 48), EVCAT_NOT_ZERO);
}

static const uint16_t desk_guest_driver_kinds[13] = {
    GUEST_GUESTMON_POINTER_MOVE, GUEST_GUESTMON_BUTTON, GUEST_GUESTMON_KEY,
    GUEST_GUESTMON_SCREENDUMP, GUEST_GUESTMON_DONE, GUEST_GUESTMON_SHOT_DONE,
    GUEST_GUESTMON_FAILED, GUEST_GUESTMON_UP, GUEST_GUESTMON_DOWN,
    GUEST_GUESTMON_VM_EVENT, GUEST_CONSOLELOCK_PROBE, GUEST_CONSOLELOCK_LOCKED,
    GUEST_CONSOLELOCK_UNLOCKED,
};

static const uint16_t desk_guest_driver_values[13] = {
    4138, 4139, 4140, 4141, 4142, 4143, 4144, 4145, 4146, 4147, 4148, 4149, 4150,
};

static const ev_entry *const desk_guest_driver_entries[13] = {
    &guestmon_pointer_move_entry, &guestmon_button_entry, &guestmon_key_entry,
    &guestmon_screendump_entry, &guestmon_done_entry, &guestmon_shot_done_entry,
    &guestmon_failed_entry, &guestmon_up_entry, &guestmon_down_entry,
    &guestmon_vm_event_entry, &consolelock_probe_entry, &consolelock_locked_entry,
    &consolelock_unlocked_entry,
};

static void t_guest_catalog_binds_driver_libraries(ctest_t *test) {
    CHECK_EQ_U64(test, guest_catalog.entry_count, 57);
    CHECK_EQ_U64(test, guest_catalog.library_count, 3);
    CHECK(test, guest_catalog.libraries[1] == &guestmon_library);
    CHECK(test, guest_catalog.libraries[2] == &consolelock_library);
    for (uint16_t index = 0u; index < 13u; index++) {
        CHECK_EQ_U64(test, desk_guest_driver_kinds[index], desk_guest_driver_values[index]);
        CHECK(test, guest_catalog.entries[42u + index] == desk_guest_driver_entries[index]);
    }
}

CTEST_SUITE("guest_catalog",
            {"guest_catalog_pins_limits_and_kinds", t_guest_catalog_pins_limits_and_kinds},
            {"guest_catalog_pins_screen_kinds_and_limits", t_guest_catalog_pins_screen_kinds_and_limits},
            {"guest_catalog_pins_borders_and_sizes", t_guest_catalog_pins_borders_and_sizes},
            {"guest_type_wanted_tail_bounds", t_guest_type_wanted_tail_bounds},
            {"guest_output_ranges_checked", t_guest_output_ranges_checked},
            {"guest_reserved_bytes_must_be_zero", t_guest_reserved_bytes_must_be_zero},
            {"guest_screen_ranges_checked", t_guest_screen_ranges_checked},
            {"guest_console_entries_and_ranges", t_guest_console_entries_and_ranges},
            {"guest_driver_entries_and_ranges", t_guest_driver_entries_and_ranges},
            {"guest_move_wanted_entry_and_layout", t_guest_move_wanted_entry_and_layout},
            {"guest_life_and_clock_entries_and_ranges", t_guest_life_and_clock_entries_and_ranges},
            {"guest_blob_entries_and_layout", t_guest_blob_entries_and_layout},
            {"guest_catalog_binds_driver_libraries", t_guest_catalog_binds_driver_libraries})
