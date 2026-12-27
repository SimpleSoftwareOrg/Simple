#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

static findingformkit_text text;
static findingform form;
static char small[FINDINGFORMKIT_ROOM];
static char max_why[FINDINGFORM_WHY_MAX];

static void refused(ctest_t *test, findingform_reason wanted) {
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    core_buf_put_str(&text.into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, findingform_write(&form, &text.into), wanted);
    CHECK(test, !core_buf_overflow(&text.into));
    CHECK_EQ_U64(test, core_buf_len(&text.into), sizeof "before" - 1u);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into), "before");
    findingformkit_sample(&form);
}

static void check_room(ctest_t *test, size_t room, size_t needed) {
    core_buf_t into;
    findingform_reason reason;
    CHECK(test, core_buf_init(&into, small, room));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    reason = findingform_write(&form, &into);
    CHECK_EQ_U64(test, reason, room == needed ? FINDINGFORM_FINE : FINDINGFORM_NO_ROOM);
    if (room == needed) {
        CHECK(test, !core_buf_overflow(&into));
        CHECK_EQ_U64(test, core_buf_len(&into), needed - 1u);
        return;
    }
    if (room < sizeof "before") {
        CHECK(test, core_buf_overflow(&into));
        CHECK_EQ_U64(test, core_buf_len(&into), 0u);
        CHECK_EQ_STR(test, core_buf_cstr(&into), "");
        return;
    }
    CHECK(test, !core_buf_overflow(&into));
    CHECK_EQ_U64(test, core_buf_len(&into), sizeof "before" - 1u);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
}

static void t_no_room_at_every_length_keeps_buffer(ctest_t *test) {
    size_t needed;
    findingformkit_sample(&form);
    needed = sizeof "before" + findingformkit_write(&text, &form).len;
    for (size_t room = 0u; room <= needed; room++) check_room(test, room, needed);
}

static void t_invalid_forms_leave_buffer_unchanged(ctest_t *test) {
    findingformkit_sample(&form);
    memset(form.base, 0, sizeof form.base);
    refused(test, FINDINGFORM_BAD_LINE);
    memset(form.patch, 0, sizeof form.patch);
    refused(test, FINDINGFORM_BAD_LINE);
    form.verdict = FINDINGFORM_NOT_SAID;
    refused(test, FINDINGFORM_BAD_LINE);
    form.count = FINDINGFORM_MAX + 1u;
    refused(test, FINDINGFORM_TOO_MANY);
    form.verdict = FINDINGFORM_APPROVE;
    refused(test, FINDINGFORM_CONTRADICTION);
    form.count = 0u;
    form.verdict = FINDINGFORM_REPAIR;
    refused(test, FINDINGFORM_CONTRADICTION);
}

static void t_invalid_findings_leave_buffer_unchanged(ctest_t *test) {
    findingformkit_sample(&form);
    form.finding[0].path = core_str_from_cstr("../bad");
    refused(test, FINDINGFORM_BAD_LINE);
    form.finding[0].path = core_str_from_cstr("lib/a b.c");
    refused(test, FINDINGFORM_BAD_LINE);
    form.finding[0].path = core_str_from_cstr("-");
    form.finding[0].place = 1u;
    refused(test, FINDINGFORM_BAD_LINE);
    form.finding[0].why = core_str_from_cstr("bad\nwhy");
    refused(test, FINDINGFORM_BAD_LINE);
    form.finding[0].why = core_str_from_cstr("bad ");
    refused(test, FINDINGFORM_BAD_LINE);
    form.finding[1].weight = FINDINGFORM_MUST;
    form.finding[0].weight = (findingform_weight)0;
    refused(test, FINDINGFORM_BAD_LINE);
    form.verdict = FINDINGFORM_APPROVE;
    form.count = 1u;
    form.finding[0].weight = (findingform_weight)3;
    refused(test, FINDINGFORM_BAD_LINE);
}

static void t_whole_and_line_are_ignored_when_writing(ctest_t *test) {
    core_str_t first;
    core_str_t second;
    findingformkit_sample(&form);
    form.whole = false;
    form.finding[0].line = 999u;
    first = findingformkit_write(&text, &form);
    form.whole = true;
    form.finding[0].line = 1u;
    second = (core_str_t){small, 0};
    CHECK(test, core_buf_init(&text.into, small, sizeof small));
    CHECK_EQ_U64(test, findingform_write(&form, &text.into), FINDINGFORM_FINE);
    second = core_buf_str(&text.into);
    CHECK(test, core_str_eq(first, second));
}

static void t_exact_and_over_size_limit(ctest_t *test) {
    size_t base_len;
    findingformkit_sample(&form);
    memset(max_why, 'w', sizeof max_why);
    form.count = FINDINGFORM_MAX;
    for (uint32_t place = 0u; place < FINDINGFORM_MAX; place++) {
        form.finding[place] = (findingform_finding){
            .path = core_str_from_cstr("lib/entry00.c"),
            .why = {max_why, FINDINGFORM_WHY_MAX},
            .place = 1u,
            .weight = FINDINGFORM_MUST,
        };
    }
    form.finding[FINDINGFORM_MAX - 1u].why.len = 1u;
    base_len = findingformkit_write(&text, &form).len;
    CHECK(test, base_len < FINDINGFORM_BYTES);
    form.finding[FINDINGFORM_MAX - 1u].why.len = 1u + FINDINGFORM_BYTES - base_len;
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    core_buf_put_str(&text.into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, findingform_write(&form, &text.into), FINDINGFORM_FINE);
    CHECK(test, !core_buf_overflow(&text.into));
    CHECK_EQ_U64(test, core_buf_len(&text.into), (sizeof "before" - 1u) + FINDINGFORM_BYTES);
    form.finding[FINDINGFORM_MAX - 1u].why.len++;
    refused(test, FINDINGFORM_TOO_LONG);
}

CTEST_SUITE("findingform_write", {"no_room_at_every_length_keeps_buffer", t_no_room_at_every_length_keeps_buffer},
            {"invalid_forms_leave_buffer_unchanged", t_invalid_forms_leave_buffer_unchanged},
            {"invalid_findings_leave_buffer_unchanged", t_invalid_findings_leave_buffer_unchanged},
            {"whole_and_line_are_ignored_when_writing", t_whole_and_line_are_ignored_when_writing},
            {"exact_and_over_size_limit", t_exact_and_over_size_limit})
