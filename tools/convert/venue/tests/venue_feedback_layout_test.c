#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/old/old_feedback.h"

static void kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_REQUESTS_OPEN, 768);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT, 772);
    CHECK_EQ_U64(test, OLD_REQUESTS_OPENED, 832);
    CHECK_EQ_U64(test, OLD_REQUESTS_TITLE_PART, 833);
    CHECK_EQ_U64(test, OLD_REQUESTS_BODY_PART, 834);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITED, 835);
    CHECK_EQ_U64(test, OLD_REQUESTS_STATUS_SET, 836);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENTED, 837);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT_PART, 838);
    CHECK_EQ_U64(test, OLD_REQUESTS_REJECTED, 839);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_TITLE, 1);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_BODY, 2);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_COMMENT, 3);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITS_TITLE, 1);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITS_BODY, 2);
}

static void limits(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_REQUESTS_NOTE_BYTES, 48);
    CHECK_EQ_U64(test, OLD_REQUESTS_TITLE_MAX, 160);
    CHECK_EQ_U64(test, OLD_REQUESTS_BODY_MAX, 4096);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT_MAX, 1024);
    CHECK_EQ_U64(test, OLD_REQUESTS_PART_BYTES, 52);
    CHECK_EQ_U64(test, OLD_REQUESTS_OWNER_BYTES, 16);
}

static void open_and_edit(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_open_t), 24);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, request_id), 8);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, author), 12);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, title_len), 16);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, body_len), 18);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, kind), 20);
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, reserved), 21);
    CHECK_EQ_U64(test, sizeof(old_requests_edit_t), 24);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, request), 8);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, person), 12);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, title_len), 16);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, body_len), 18);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, edits), 20);
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, reserved), 21);
}

static void status(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_status_t), 72);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, request), 8);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, person), 12);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, duplicate_of), 16);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, status), 20);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, from), 21);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, note_len), 22);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, reserved), 23);
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, note), 24);
}

static void comment_and_rejection(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_comment_t), 24);
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, comment_id), 8);
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, request), 12);
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, author), 16);
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, len), 20);
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, reserved), 22);
    CHECK_EQ_U64(test, sizeof(old_requests_rejected_t), 8);
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, reason), 6);
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, field), 7);
}

static void part(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_part_t), 72);
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, field), 16);
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, part), 17);
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, parts), 18);
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, length), 19);
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, text), 20);
}

static void t_vendored_feedback_layouts_equal_old_headers(ctest_t *test) {
    kinds(test);
    limits(test);
    open_and_edit(test);
    status(test);
    comment_and_rejection(test);
    part(test);
}

CTEST_SUITE("venue_feedback_layout",
            {"vendored_feedback_layouts_equal_old_headers", t_vendored_feedback_layouts_equal_old_headers})
