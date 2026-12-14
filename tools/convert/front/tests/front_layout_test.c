#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "tools/convert/front/old/old_notify.h"

static void t_the_old_kind_numbers_equal_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_NOTIFY_MARK_DONE, 2816);
    CHECK_EQ_U64(test, OLD_NOTIFY_PUT_NOTE, 2817);
    CHECK_EQ_U64(test, OLD_NOTIFY_OPENED, 2880);
    CHECK_EQ_U64(test, OLD_NOTIFY_DONE, 2881);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_SET, 2882);
    CHECK_EQ_U64(test, OLD_NOTIFY_REJECTED, 2883);
    CHECK_EQ_U64(test, OLD_NOTIFY_RAISE, 2944);
    CHECK_EQ_U64(test, OLD_NOTIFY_VERSION, 1);
}

static void t_the_old_limits_equal_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_NOTIFY_TITLE_BYTES, 32);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_MAX, 160);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_POOL, 131072);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_FIELD, 1);
    CHECK_EQ_U64(test, OLD_NOTIFY_SUBJECT_BYTES, 16);
    CHECK_EQ_U64(test, OLD_NOTIFY_PART_BYTES, 52);
}

static void t_the_opened_layout_equals_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_opened_t), 72);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, raised_utc), 0);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, amount_cents), 8);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, subject), 16);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, title), 32);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, night), 64);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, kind), 68);
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, reserved), 70);
}

static void t_the_done_layout_equals_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_done_t), 24);
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, notification), 0);
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, person), 4);
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, done_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, note_len), 16);
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, reserved), 18);
}

static void t_the_rejected_and_part_layouts_equal_the_old_headers(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_rejected_t), 8);
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, notification), 0);
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, reason), 6);
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, reserved), 7);
    CHECK_EQ_U64(test, sizeof(old_notify_part_t), 72);
    CHECK_EQ_U64(test, offsetof(old_notify_part_t, field), 16);
    CHECK_EQ_U64(test, offsetof(old_notify_part_t, text), 20);
}

CTEST_SUITE("front_layout", {"the_old_kind_numbers_equal_the_old_header", t_the_old_kind_numbers_equal_the_old_header},
            {"the_old_limits_equal_the_old_header", t_the_old_limits_equal_the_old_header},
            {"the_opened_layout_equals_the_old_header", t_the_opened_layout_equals_the_old_header},
            {"the_done_layout_equals_the_old_header", t_the_done_layout_equals_the_old_header},
            {"the_rejected_and_part_layouts_equal_the_old_headers", t_the_rejected_and_part_layouts_equal_the_old_headers})
